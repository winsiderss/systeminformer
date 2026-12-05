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
#include <hwsmu.h>
#include <float.h>

// AMD SMU PM tables (undocumented float arrays keyed by exact version) and HSMP responses.

#define PHP_HW_SMU_NONE 0xFFFF

typedef enum _PHP_HW_SMU_RANGE
{
    PhpHwSmuRangeTemperature,
    PhpHwSmuRangeTemperatureLimit,
    PhpHwSmuRangePower,
    PhpHwSmuRangePowerLimit,
    PhpHwSmuRangeCurrent,
    PhpHwSmuRangeCurrentLimit,
    PhpHwSmuRangeRailVoltage,
    PhpHwSmuRangeCoreVoltage,
    PhpHwSmuRangeFabricClock,
    PhpHwSmuRangeCoreClock,
    PhpHwSmuRangePercent,
    PhpHwSmuRangeBandwidth,
    PhpHwSmuRangeMaximum
} PHP_HW_SMU_RANGE;

// Plausible mailbox values, inclusive; anything else is dropped. Table values
// use only whether a range takes zero (PhpHwSmuTableValue).
static CONST struct { FLOAT Minimum; FLOAT Maximum; } PhpHwSmuRanges[PhpHwSmuRangeMaximum] =
{
    { 1.0f, 150.0f }, // degrees Celsius; a zero is an unpopulated CCD or core
    { 40.0f, 150.0f },
    { 0.0f, 2000.0f }, // watts
    { 1.0f, 10000.0f }, // PBO motherboard limits reach thousands
    { 0.0f, 2000.0f }, // amperes
    { 1.0f, 10000.0f },
    { 0.2f, 2.5f }, // volts
    { 0.0f, 2.5f }, // a sleeping core reads zero
    { 100.0f, 10000.0f }, // MHz
    { 0.0f, 10000.0f }, // a sleeping core reads zero
    { 0.0f, 100.0f },
    { 0.0f, 4096000.0f }, // MB/s
};

typedef struct _PHP_HW_SMU_FIELD
{
    USHORT Index; // float index in the table
    UCHAR Kind; // PH_HW_NAMED_SENSOR_KIND
    UCHAR Range; // PHP_HW_SMU_RANGE
    USHORT Id; // PH_HW_SMU_ID
    PCWSTR Name;
} PHP_HW_SMU_FIELD, *PPHP_HW_SMU_FIELD;
typedef CONST PHP_HW_SMU_FIELD *PCPHP_HW_SMU_FIELD;

typedef struct _PHP_HW_SMU_LAYOUT
{
    ULONG Version;
    PCPHP_HW_SMU_FIELD Fields;
    ULONG FieldCount;
    USHORT Mclk; // DDR MEMCLK when MclkIsDdr, else published as is
    BOOLEAN MclkIsDdr;
    UCHAR L3Count;
    USHORT L3Temperature;
    UCHAR CoreSlots;
    USHORT CorePower; // per-core arrays of CoreSlots floats
    USHORT CoreVoltage;
    USHORT CoreTemperature;
    USHORT CoreClock; // GHz
    USHORT CoreEffectiveClock; // GHz; presence only
    USHORT CoreC0; // percent; presence only
    USHORT CoreCc6; // percent
    USHORT CoreCurrent; // amperes
    USHORT Fit; // FIT limit, with the FIT value at the next index
    USHORT ProchotResidency; // percent
    USHORT Mp5Load; // percent
    USHORT SmuLoad; // percent
} PHP_HW_SMU_LAYOUT, *PPHP_HW_SMU_LAYOUT;
typedef CONST PHP_HW_SMU_LAYOUT *PCPHP_HW_SMU_LAYOUT;

#define PHP_SMU_FIELD(Index, Kind, Range, Id, Name) { (Index), (UCHAR)PhHwNamedSensor##Kind, (UCHAR)PhpHwSmuRange##Range, (USHORT)PhHwSmuId##Id, (Name) }

// Matisse 0x240903 (<= 8 cores)
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields240903[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(37, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFitPc, L"Voltage limit (FIT PC)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(60, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(61, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(62, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(63, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(115, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(125, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(126, SmuVoltage, RailVoltage, Vddg, L"VDDG"),
    PHP_SMU_FIELD(130, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(135, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(145, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(146, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Matisse 0x240803 (16 cores)
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields240803[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(37, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFitPc, L"Voltage limit (FIT PC)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(60, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(61, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(62, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(63, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(115, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(125, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(126, SmuVoltage, RailVoltage, Vddg, L"VDDG"),
    PHP_SMU_FIELD(130, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(135, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(145, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(146, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Vermeer 0x380804 (16 cores): core arrays, package C6 and L3 not decoded
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields380804[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(127, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(138, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(139, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(166, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(167, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Vermeer 0x380805 (16 cores)
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields380805[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(127, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(138, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(139, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(155, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(169, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(170, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Vermeer 0x380904 (<= 8 cores)
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields380904[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(127, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(138, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(139, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(152, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(166, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(167, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Vermeer 0x380905 (<= 8 cores)
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields380905[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Ppt, L"PPT limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(4, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(29, SmuPower, Power, Socket, L"Socket"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(127, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(138, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(139, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(155, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(169, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(170, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Matisse 0x240802 and 0x240902: fabric clocks and SoC rails only
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields240802[] =
{
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(36, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(37, SmuVoltage, RailVoltage, VoltageLimitFitPc, L"Voltage limit (FIT PC)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(44, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(47, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(49, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(59, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(60, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(61, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(62, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(63, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(114, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(124, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(125, SmuVoltage, RailVoltage, Vddg, L"VDDG"),
    PHP_SMU_FIELD(129, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(144, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(145, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Milan/Chagall 0x2d0008
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields2d0008[] =
{
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(25, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(29, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(30, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(31, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(32, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(33, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(42, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(43, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(49, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(50, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(52, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(54, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(70, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(71, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(72, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(73, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(140, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(141, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(147, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(170, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(171, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Vermeer 0x2d0803 and 0x2d0903
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields2d0803[] =
{
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(37, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(40, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(41, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(44, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(45, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(47, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(49, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(63, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(126, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(136, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(142, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(163, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(164, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Milan/Chagall 0x380005, 0x380505, 0x380605 and 0x380705
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields380005[] =
{
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(10, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(27, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(28, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(30, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(45, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(46, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(48, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(50, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(64, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(65, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(66, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfXgmi, L"DF xGMI"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(69, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(127, SmuTemperature, Temperature, Soc, L"SoC"),
    PHP_SMU_FIELD(137, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(138, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(139, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(169, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(170, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// The APU (limit, value) pairs from 0 to 23.
// PPT APU reads zero without a split budget and takes the limit range; the graphics temperature is in the tails.
#define PHP_SMU_APU_LIMITS \
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Stapm, L"STAPM limit"), \
    PHP_SMU_FIELD(1, SmuPower, Power, Stapm, L"STAPM"), \
    PHP_SMU_FIELD(2, SmuPowerLimit, PowerLimit, PptFast, L"PPT fast limit"), \
    PHP_SMU_FIELD(3, SmuPower, Power, PptFast, L"PPT fast"), \
    PHP_SMU_FIELD(4, SmuPowerLimit, PowerLimit, PptSlow, L"PPT slow limit"), \
    PHP_SMU_FIELD(5, SmuPower, Power, PptSlow, L"PPT slow"), \
    PHP_SMU_FIELD(6, SmuPowerLimit, PowerLimit, PptApu, L"PPT APU limit"), \
    PHP_SMU_FIELD(7, SmuPower, PowerLimit, PptApu, L"PPT APU"), \
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"), \
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"), \
    PHP_SMU_FIELD(10, SmuCurrentLimit, CurrentLimit, TdcSoc, L"TDC SoC limit"), \
    PHP_SMU_FIELD(11, SmuCurrent, Current, TdcSoc, L"TDC SoC"), \
    PHP_SMU_FIELD(12, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"), \
    PHP_SMU_FIELD(13, SmuCurrent, Current, Edc, L"EDC"), \
    PHP_SMU_FIELD(16, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"), \
    PHP_SMU_FIELD(17, SmuTemperature, Temperature, Tctl, L"Tctl"), \
    PHP_SMU_FIELD(18, SmuTemperatureLimit, TemperatureLimit, GfxThermal, L"Graphics thermal limit"), \
    PHP_SMU_FIELD(20, SmuTemperatureLimit, TemperatureLimit, SocThermal, L"SoC thermal limit"), \
    PHP_SMU_FIELD(21, SmuTemperature, Temperature, SocThermal, L"SoC thermal"), \
    PHP_SMU_FIELD(22, SmuTemperatureLimit, TemperatureLimit, Skin, L"Skin limit"), \
    PHP_SMU_FIELD(23, SmuTemperature, Temperature, Skin, L"Skin")

// The APU header shared by Renoir and Cezanne: the pairs, and rail powers 34 and 36.
#define PHP_SMU_APU_HEADER \
    PHP_SMU_APU_LIMITS, \
    PHP_SMU_FIELD(34, SmuPower, Power, CoreRail, L"Core rail"), \
    PHP_SMU_FIELD(36, SmuPower, Power, MemRail, L"Memory rail"), \
    PHP_SMU_FIELD(38, SmuPower, Power, Socket, L"Socket")

// Raven Ridge 0x1E0004: currents, SoC rail, iGPU and fabric; the header past TDC/EDC is not decoded
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields1e0004[] =
{
    PHP_SMU_FIELD(7, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(63, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(66, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(67, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(150, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(151, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(154, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(165, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(166, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(177, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(363, SmuPower, Power, RestOfChip, L"Rest of chip"),
};

// Renoir 0x370000, 0x370001: header, SoC rail and fabric clocks; per-core arrays and VDDP held
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields370000[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(61, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(100, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(118, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(119, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(126, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(127, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(128, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(301, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(302, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

static CONST PHP_HW_SMU_FIELD PhpHwSmuFields370001[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(61, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(100, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(178, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(179, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(186, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(187, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(361, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(362, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Renoir 0x370002: the SoC rail moved to 102
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields370002[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(61, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(102, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(180, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(363, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(364, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Renoir 0x370003, 0x370004; the iGPU clock uses the fabric range so a GHz value is dropped
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields370003[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(61, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(102, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(104, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(180, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(336, SmuPower, Power, L3, L"L3"),
    PHP_SMU_FIELD(338, SmuVoltage, RailVoltage, Vddm, L"VDDM"),
    PHP_SMU_FIELD(340, SmuTemperature, Temperature, L3, L"L3"),
    PHP_SMU_FIELD(362, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(363, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(365, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(371, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(372, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Renoir 0x370005; EDC SoC (14/15) reads zero
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields370005[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(61, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(102, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(104, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(180, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(343, SmuPower, Power, L3, L"L3"),
    PHP_SMU_FIELD(345, SmuVoltage, RailVoltage, Vddm, L"VDDM"),
    PHP_SMU_FIELD(347, SmuTemperature, Temperature, L3, L"L3"),
    PHP_SMU_FIELD(369, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(370, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(372, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(378, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(379, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Cezanne 0x400001: fabric clocks, SoC rails and iGPU only
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields400001[] =
{
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(34, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(36, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(63, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(103, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(182, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(191, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(384, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(385, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(387, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(393, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(394, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(551, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
};

// Cezanne 0x400002: fabric clocks, SoC rails and iGPU only
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields400002[] =
{
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(34, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(36, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(63, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(103, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(180, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(390, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(391, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(393, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(399, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(400, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(557, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
};

// Cezanne 0x400003: fabric clocks, SoC rails and iGPU only
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields400003[] =
{
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(34, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(36, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(63, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(103, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(180, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(188, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(398, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(399, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(401, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(408, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(409, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(564, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
};

// Cezanne 0x400004 and 0x400005
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields400005[] =
{
    PHP_SMU_APU_HEADER,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(42, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(62, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(63, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(99, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(100, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(103, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(104, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(181, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(182, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(189, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(190, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(191, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(384, SmuPower, Power, L3, L"L3"),
    PHP_SMU_FIELD(385, SmuVoltage, RailVoltage, Vddm, L"VDDM"),
    PHP_SMU_FIELD(386, SmuTemperature, Temperature, L3, L"L3"),
    PHP_SMU_FIELD(399, SmuVoltage, RailVoltage, Gfx, L"iGPU"),
    PHP_SMU_FIELD(400, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(402, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(409, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(410, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(565, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
};

// Rembrandt 0x450004
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields450004[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(39, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(40, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(41, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(42, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(43, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(55, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(56, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(57, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(58, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(73, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(74, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(111, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(114, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(115, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(197, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(198, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(205, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(206, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(207, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(425, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(426, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Rembrandt 0x450005
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields450005[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(39, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(40, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(41, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(42, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(43, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(55, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(56, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(57, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(58, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(73, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(74, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(111, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(114, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(115, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(200, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(201, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(208, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(209, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(210, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(428, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(429, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Phoenix 0x4c0003 to 0x4c0006
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields4c0003[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(39, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(40, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(41, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(42, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(43, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(55, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(56, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(57, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(58, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(73, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(74, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(111, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(114, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(115, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(194, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(195, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(202, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(203, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(204, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(223, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(224, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Phoenix 0x4c0007
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields4c0007[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(39, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(40, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(41, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(42, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(43, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(48, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(55, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(56, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(57, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(58, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(73, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(74, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(111, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(114, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(115, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(195, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(196, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(203, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(204, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(205, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(224, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(225, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Phoenix 0x4c0008
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields4c0008[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(36, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(38, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(39, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(52, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(69, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(70, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(106, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(107, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(111, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(191, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(192, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(199, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(200, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(201, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(220, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(221, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Phoenix 0x4c0009
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields4c0009[] =
{
    PHP_SMU_APU_LIMITS,
    PHP_SMU_FIELD(14, SmuCurrentLimit, CurrentLimit, EdcSoc, L"EDC SoC limit"),
    PHP_SMU_FIELD(15, SmuCurrent, Current, EdcSoc, L"EDC SoC"),
    PHP_SMU_FIELD(19, SmuTemperature, Temperature, Gfx, L"iGPU"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(35, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(36, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(37, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(38, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(39, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(44, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(45, SmuClockLimit, FabricClock, FrequencyLimitStapm, L"Frequency limit (STAPM)"),
    PHP_SMU_FIELD(46, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(47, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(49, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(50, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(51, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(52, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(54, SmuClockLimit, FabricClock, FrequencyLimitCca, L"Frequency limit (CCA)"),
    PHP_SMU_FIELD(69, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(70, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(106, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(107, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(111, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(112, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(194, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(195, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(202, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(203, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(204, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(223, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(224, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Strix Point 0x5d0008
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields5d0008[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Stapm, L"STAPM limit"),
    PHP_SMU_FIELD(1, SmuPower, Power, Stapm, L"STAPM"),
    PHP_SMU_FIELD(2, SmuPowerLimit, PowerLimit, PptFast, L"PPT fast limit"),
    PHP_SMU_FIELD(3, SmuPower, Power, PptFast, L"PPT fast"),
    PHP_SMU_FIELD(4, SmuPowerLimit, PowerLimit, PptSlow, L"PPT slow limit"),
    PHP_SMU_FIELD(5, SmuPower, Power, PptSlow, L"PPT slow"),
    PHP_SMU_FIELD(12, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(13, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(23, SmuTemperature, Temperature, SocThermal, L"SoC thermal"),
    PHP_SMU_FIELD(30, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(32, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(37, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(41, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(43, SmuPower, Power, SrRail, L"SR rail"),
    PHP_SMU_FIELD(49, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(95, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(96, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(175, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(176, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(180, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(181, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(273, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(276, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(277, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(312, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(313, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
};

// Raphael 0x540004
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540004[] =
{
    PHP_SMU_FIELD(3, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(47, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(48, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(50, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(52, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(53, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(55, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(57, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(58, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(60, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(61, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(62, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(70, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(74, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(86, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(94, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(211, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(268, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(274, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(282, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(285, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540104 (1 CCD): SVI3 rails as 0x540004
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540104[] =
{
    PHP_SMU_FIELD(3, SmuPower, Power, Ppt, L"PPT"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(47, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(48, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(50, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(52, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(53, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(55, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(57, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(58, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(60, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(61, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(62, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(70, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(74, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(82, SmuVoltage, RailVoltage, Vsoc, L"VSOC set point"),
    PHP_SMU_FIELD(86, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(94, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(268, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(274, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(275, SmuVoltage, RailVoltage, CoreRailPeak, L"Core rail peak"),
    PHP_SMU_FIELD(282, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(285, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Storm Peak SVI3 block (VID, V, I, -, VRM temperature for VDD, VDD1, SoC, MISC) and clocks; the header is unknown.
#define PHP_SMU_STORM_PEAK_FIELDS(SviBase, FclkIndex) \
    PHP_SMU_FIELD((SviBase) + 1, SmuVoltage, RailVoltage, CoreRail, L"Core rail"), \
    PHP_SMU_FIELD((SviBase) + 2, SmuCurrent, Current, CoreRail, L"Core rail"), \
    PHP_SMU_FIELD((SviBase) + 4, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"), \
    PHP_SMU_FIELD((SviBase) + 6, SmuVoltage, RailVoltage, CoreRail1, L"Core rail 1"), \
    PHP_SMU_FIELD((SviBase) + 7, SmuCurrent, Current, CoreRail1, L"Core rail 1"), \
    PHP_SMU_FIELD((SviBase) + 9, SmuTemperature, Temperature, CoreRail1Vrm, L"Core rail 1 VRM"), \
    PHP_SMU_FIELD((SviBase) + 11, SmuVoltage, RailVoltage, SocRail, L"SoC rail"), \
    PHP_SMU_FIELD((SviBase) + 12, SmuCurrent, Current, SocRail, L"SoC rail"), \
    PHP_SMU_FIELD((SviBase) + 14, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"), \
    PHP_SMU_FIELD((SviBase) + 16, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"), \
    PHP_SMU_FIELD((SviBase) + 17, SmuCurrent, Current, MiscRail, L"Misc rail"), \
    PHP_SMU_FIELD((SviBase) + 19, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"), \
    PHP_SMU_FIELD((FclkIndex), SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"), \
    PHP_SMU_FIELD((FclkIndex) + 5, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)")

// Storm Peak 0x5C0002, 0x5C0102, 0x5C0202, 0x5C0302 and 0x5C0402
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields5c0002[] =
{
    PHP_SMU_STORM_PEAK_FIELDS(61, 101),
    PHP_SMU_FIELD(12, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(28, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(29, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(39, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(51, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(52, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(81, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(82, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(139, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(140, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(141, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(142, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(145, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(182, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(324, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(337, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(338, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Storm Peak 0x5C0003, 0x5C0103, 0x5C0203, 0x5C0303 and 0x5C0403
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields5c0203[] =
{
    PHP_SMU_STORM_PEAK_FIELDS(63, 103),
    PHP_SMU_FIELD(12, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(24, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(25, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(26, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(28, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(29, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(40, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(41, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(53, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(54, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(83, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(84, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(141, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(142, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(143, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(144, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(147, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(184, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(326, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(340, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(341, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Shimada Peak 0x730204-0x731004: SVI3 VDD and SoC/MISC rails, clocks and CLDO
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields730204[] =
{
    PHP_SMU_FIELD(12, SmuVoltage, RailVoltage, VoltageLimitLuvl, L"Voltage limit (LUVL)"),
    PHP_SMU_FIELD(38, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(39, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(40, SmuPower, Power, Vddio, L"VDDIO"),
    PHP_SMU_FIELD(42, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(43, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(52, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(53, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(55, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(57, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(58, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(59, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(76, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(77, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(95, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(96, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(98, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(105, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(110, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(114, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(115, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(131, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(135, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(165, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(166, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(167, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(168, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(171, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(208, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(371, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(376, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(391, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(392, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
    PHP_SMU_FIELD(453, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(455, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
};

// Raphael SoC rail with the fabric clocks after it; VDDP at its own word.
#define PHP_SMU_RAPHAEL_FIELDS(SocIndex, VddpIndex) \
    PHP_SMU_FIELD((SocIndex), SmuVoltage, RailVoltage, SocRail, L"SoC rail"), \
    PHP_SMU_FIELD((SocIndex) + 18, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"), \
    PHP_SMU_FIELD((SocIndex) + 22, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"), \
    PHP_SMU_FIELD((VddpIndex), SmuVoltage, RailVoltage, Vddp, L"VDDP")

// Raphael 0x540000, 0x540001, 0x540100 and 0x540101
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540000[] =
{
    PHP_SMU_RAPHAEL_FIELDS(33, 241),
    PHP_SMU_FIELD(2, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(3, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(5, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(10, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(11, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(12, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(13, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(14, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(15, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(18, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(19, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(20, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(21, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(22, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(23, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(24, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(25, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(26, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(28, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(29, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(31, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(34, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(36, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(39, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(41, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(42, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(43, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(67, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(68, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(75, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(76, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(77, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(192, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(247, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(255, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(256, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(257, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540002 and 0x540102
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540002[] =
{
    PHP_SMU_RAPHAEL_FIELDS(46, 254),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(44, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(47, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(49, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(51, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(52, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(54, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(55, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(56, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(80, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(81, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(88, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(89, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(90, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(205, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(260, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(268, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(270, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(271, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540003 and 0x540103
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540003[] =
{
    PHP_SMU_RAPHAEL_FIELDS(46, 262),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(41, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(42, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(44, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(47, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(49, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(51, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(52, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(54, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(55, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(56, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(80, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(81, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(88, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(89, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(90, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(205, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(268, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(276, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(278, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(279, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540005 and 0x540105
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540005[] =
{
    PHP_SMU_RAPHAEL_FIELDS(52, 268),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(34, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(38, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(47, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(48, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(50, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(53, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(55, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(57, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(58, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(60, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(61, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(62, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(86, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(94, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(211, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(274, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(282, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(285, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540108
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540108[] =
{
    PHP_SMU_RAPHAEL_FIELDS(53, 269),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(40, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(48, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(49, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(51, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(54, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(56, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(58, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(59, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(61, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(62, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(63, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(88, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(97, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(212, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(275, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(286, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(287, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Raphael 0x540208: fabric clocks and SoC rails only
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields540208[] =
{
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Die, L"Die (average)"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(40, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(48, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(49, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(51, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(53, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(54, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(56, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(58, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(59, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(61, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(62, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(63, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(71, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(75, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(88, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(97, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(212, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(269, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(275, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(286, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(287, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

// Granite Ridge and Fire Range 0x620105, 0x620205, 0x621102 and 0x621202: (limit, value) pairs from 0 to 11;
// STAPM and PPT slow read zero on AM5 and take the limit range. Misc rail VID (58) not decoded.
static CONST PHP_HW_SMU_FIELD PhpHwSmuFields620205[] =
{
    PHP_SMU_FIELD(0, SmuPowerLimit, PowerLimit, Stapm, L"STAPM limit"),
    PHP_SMU_FIELD(1, SmuPower, PowerLimit, Stapm, L"STAPM"),
    PHP_SMU_FIELD(2, SmuPowerLimit, PowerLimit, PptFast, L"PPT fast limit"),
    PHP_SMU_FIELD(3, SmuPower, Power, PptFast, L"PPT fast"),
    PHP_SMU_FIELD(4, SmuPowerLimit, PowerLimit, PptSlow, L"PPT slow limit"),
    PHP_SMU_FIELD(5, SmuPower, PowerLimit, PptSlow, L"PPT slow"),
    PHP_SMU_FIELD(8, SmuCurrentLimit, CurrentLimit, Tdc, L"TDC limit"),
    PHP_SMU_FIELD(9, SmuCurrent, Current, Tdc, L"TDC"),
    PHP_SMU_FIELD(10, SmuTemperatureLimit, TemperatureLimit, Thermal, L"Thermal limit"),
    PHP_SMU_FIELD(11, SmuTemperature, Temperature, Tctl, L"Tctl"),
    PHP_SMU_FIELD(18, SmuVoltage, RailVoltage, CoreRailPeak, L"Core rail peak"),
    PHP_SMU_FIELD(19, SmuVoltage, RailVoltage, CoreRailAverage, L"Core rail average"),
    PHP_SMU_FIELD(20, SmuPower, Power, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(21, SmuPower, Power, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(22, SmuPower, Power, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(23, SmuPower, Power, MemRail, L"Memory rail"),
    PHP_SMU_FIELD(24, SmuPower, Power, Vdd18, L"VDD18"),
    PHP_SMU_FIELD(25, SmuPower, Power, RestOfChip, L"Rest of chip"),
    PHP_SMU_FIELD(28, SmuClockLimit, FabricClock, FrequencyLimitPpt, L"Frequency limit (PPT)"),
    PHP_SMU_FIELD(29, SmuClockLimit, FabricClock, FrequencyLimitPptSlow, L"Frequency limit (PPT slow)"),
    PHP_SMU_FIELD(31, SmuClockLimit, FabricClock, FrequencyLimitTdc, L"Frequency limit (TDC)"),
    PHP_SMU_FIELD(32, SmuClockLimit, FabricClock, FrequencyLimitThermal, L"Frequency limit (thermal)"),
    PHP_SMU_FIELD(33, SmuClockLimit, FabricClock, FrequencyLimitHtfmax, L"Frequency limit (HTFmax)"),
    PHP_SMU_FIELD(35, SmuClockLimit, FabricClock, FrequencyLimitProchot, L"Frequency limit (PROCHOT)"),
    PHP_SMU_FIELD(36, SmuClockLimit, FabricClock, FrequencyLimitVid, L"Frequency limit (VID)"),
    PHP_SMU_FIELD(37, SmuClockLimit, FabricClock, FrequencyLimitEdc, L"Frequency limit (EDC)"),
    PHP_SMU_FIELD(38, SmuClockLimit, FabricClock, FrequencyLimitCstateBoost, L"Frequency limit (C-state boost)"),
    PHP_SMU_FIELD(39, SmuVoltage, RailVoltage, VoltageLimitFit, L"Voltage limit (FIT)"),
    PHP_SMU_FIELD(40, SmuVoltage, RailVoltage, VoltageLimitLatchup, L"Voltage limit (latchup)"),
    PHP_SMU_FIELD(49, SmuVoltage, RailVoltage, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(50, SmuCurrent, Current, CoreRail, L"Core rail"),
    PHP_SMU_FIELD(52, SmuTemperature, Temperature, CoreRailVrm, L"Core rail VRM"),
    PHP_SMU_FIELD(54, SmuVoltage, RailVoltage, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(55, SmuCurrent, Current, SocRail, L"SoC rail"),
    PHP_SMU_FIELD(57, SmuTemperature, Temperature, SocRailVrm, L"SoC rail VRM"),
    PHP_SMU_FIELD(59, SmuVoltage, RailVoltage, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(60, SmuCurrent, Current, MiscRail, L"Misc rail"),
    PHP_SMU_FIELD(62, SmuTemperature, Temperature, MiscRailVrm, L"Misc rail VRM"),
    PHP_SMU_FIELD(63, SmuCurrentLimit, CurrentLimit, Edc, L"EDC limit"),
    PHP_SMU_FIELD(64, SmuCurrent, Current, Edc, L"EDC"),
    PHP_SMU_FIELD(71, SmuClock, FabricClock, Fclk, L"Fabric (FCLK)"),
    PHP_SMU_FIELD(75, SmuMemoryClock, FabricClock, Uclk, L"Controller (UCLK)"),
    PHP_SMU_FIELD(83, SmuVoltage, RailVoltage, Vsoc, L"VSOC set point"),
    PHP_SMU_FIELD(86, SmuVoltage, RailVoltage, Vddm, L"VDDM"),
    PHP_SMU_FIELD(87, SmuBandwidth, Bandwidth, DfCcdRead, L"DF CCD read"),
    PHP_SMU_FIELD(88, SmuBandwidth, Bandwidth, DfCcdWrite, L"DF CCD write"),
    PHP_SMU_FIELD(95, SmuBandwidth, Bandwidth, DfIo, L"DF IO"),
    PHP_SMU_FIELD(96, SmuBandwidth, Bandwidth, DramRead, L"DRAM read"),
    PHP_SMU_FIELD(97, SmuBandwidth, Bandwidth, DramWrite, L"DRAM write"),
    PHP_SMU_FIELD(107, SmuPower, Power, Gfx, L"iGPU"),
    PHP_SMU_FIELD(108, SmuClock, FabricClock, Gfx, L"iGPU"),
    PHP_SMU_FIELD(110, SmuCurrent, Current, Gfx, L"iGPU"),
    PHP_SMU_FIELD(259, SmuVoltage, RailVoltage, VddgIod, L"VDDG IOD"),
    PHP_SMU_FIELD(261, SmuVoltage, RailVoltage, VddgCcd, L"VDDG CCD"),
    PHP_SMU_FIELD(269, SmuVoltage, RailVoltage, Vddp, L"VDDP"),
    PHP_SMU_FIELD(270, SmuTemperature, Temperature, Hotspot, L"Hotspot"),
    PHP_SMU_FIELD(274, SmuClockLimit, FabricClock, FrequencyLimitGlobal, L"Frequency limit (global)"),
    PHP_SMU_FIELD(278, SmuTemperature, Temperature, Iod, L"IOD hotspot"),
    PHP_SMU_FIELD(284, SmuResidency, Percent, PackageC6, L"Package C6"),
    PHP_SMU_FIELD(298, SmuResidency, Percent, DpmLoad, L"DPM task load"),
    PHP_SMU_FIELD(299, SmuResidency, Percent, Mp1Load, L"MP1 firmware load"),
};

#define PHP_SMU_FIELDS(Fields) (Fields), RTL_NUMBER_OF(Fields)
#define PHP_SMU_CORE_SUFFIX L" (SMU)" // set apart from the per-processor sensors
#define PHP_SMU_NO_CORES 0, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE
#define PHP_SMU_NO_L3 0, PHP_HW_SMU_NONE

// Version, fields, MCLK, DDR, L3 count and base, core slots, power, voltage, temperature, clock, effective clock, C0, CC6, current.
static CONST PHP_HW_SMU_LAYOUT PhpHwSmuLayouts[] =
{
    { 0x1e0004, PHP_SMU_FIELDS(PhpHwSmuFields1e0004), 178, FALSE, PHP_SMU_NO_L3, 4, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 108, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 34, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 383 },
    { 0x240003, PHP_SMU_FIELDS(PhpHwSmuFields240803), 51, TRUE, 16, 1395, PHP_SMU_NO_CORES, 6, 134, 1571, PHP_HW_SMU_NONE },
    { 0x240503, PHP_SMU_FIELDS(PhpHwSmuFields240803), 51, TRUE, 8, 771, PHP_SMU_NO_CORES, 6, 134, 859, PHP_HW_SMU_NONE },
    { 0x240603, PHP_SMU_FIELDS(PhpHwSmuFields240803), 51, TRUE, 6, 615, PHP_SMU_NO_CORES, 6, 134, 681, PHP_HW_SMU_NONE },
    { 0x240703, PHP_SMU_FIELDS(PhpHwSmuFields240803), 51, TRUE, 4, 459, 16, 147, 163, 179, 227, 243, 259, 291, PHP_HW_SMU_NONE, 6, 134, 503, PHP_HW_SMU_NONE },
    { 0x240802, PHP_SMU_FIELDS(PhpHwSmuFields240802), 50, TRUE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 6, 133, 502, PHP_HW_SMU_NONE },
    { 0x240803, PHP_SMU_FIELDS(PhpHwSmuFields240803), 51, TRUE, 4, 459, 16, 147, 163, 179, 227, 243, 259, 291, PHP_HW_SMU_NONE, 6, 134, 503, PHP_HW_SMU_NONE },
    { 0x240902, PHP_SMU_FIELDS(PhpHwSmuFields240802), 50, TRUE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 6, 133, 324, PHP_HW_SMU_NONE },
    { 0x240903, PHP_SMU_FIELDS(PhpHwSmuFields240903), 51, TRUE, 2, 303, 8, 147, 155, 163, 187, 195, 203, 219, PHP_HW_SMU_NONE, 6, 134, 325, PHP_HW_SMU_NONE },
    { 0x2d0008, PHP_SMU_FIELDS(PhpHwSmuFields2d0008), 55, TRUE, PHP_SMU_NO_L3, 64, 172, 236, 300, 492, 556, 620, 748, PHP_HW_SMU_NONE, 6, 155, 1700, PHP_HW_SMU_NONE },
    { 0x2d0803, PHP_SMU_FIELDS(PhpHwSmuFields2d0803), 50, TRUE, PHP_SMU_NO_L3, 16, 165, 181, 197, 245, 261, 277, 309, PHP_HW_SMU_NONE, 6, 148, 547, PHP_HW_SMU_NONE },
    { 0x2d0903, PHP_SMU_FIELDS(PhpHwSmuFields2d0803), 50, TRUE, PHP_SMU_NO_L3, 8, 165, 173, 181, 205, 213, 221, 237, PHP_HW_SMU_NONE, 6, 148, 356, PHP_HW_SMU_NONE },
    { 0x370000, PHP_SMU_FIELDS(PhpHwSmuFields370000), 303, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 26, 470, PHP_HW_SMU_NONE, 483 },
    { 0x370001, PHP_SMU_FIELDS(PhpHwSmuFields370001), 363, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 26, 530, PHP_HW_SMU_NONE, 543 },
    { 0x370002, PHP_SMU_FIELDS(PhpHwSmuFields370002), 365, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 26, 532, PHP_HW_SMU_NONE, 545 },
    { 0x370003, PHP_SMU_FIELDS(PhpHwSmuFields370003), 373, FALSE, PHP_SMU_NO_L3, 8, 192, 200, 208, 232, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 26, 540, PHP_HW_SMU_NONE, 553 },
    { 0x370004, PHP_SMU_FIELDS(PhpHwSmuFields370003), 373, FALSE, PHP_SMU_NO_L3, 8, 192, 200, 208, 232, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE },
    { 0x370005, PHP_SMU_FIELDS(PhpHwSmuFields370005), 380, FALSE, PHP_SMU_NO_L3, 8, 199, 207, 215, 239, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 26, 547, PHP_HW_SMU_NONE, 560 },
    { 0x380005, PHP_SMU_FIELDS(PhpHwSmuFields380005), 51, TRUE, PHP_SMU_NO_L3, 64, 172, 236, 300, 492, 556, 620, 748, PHP_HW_SMU_NONE, 6, 154, 1764, PHP_HW_SMU_NONE },
    { 0x380505, PHP_SMU_FIELDS(PhpHwSmuFields380005), 51, TRUE, PHP_SMU_NO_L3, 32, 172, 204, 236, 332, 364, 396, 460, PHP_HW_SMU_NONE, 6, 154, 968, PHP_HW_SMU_NONE },
    { 0x380605, PHP_SMU_FIELDS(PhpHwSmuFields380005), 51, TRUE, PHP_SMU_NO_L3, 24, 172, 196, 220, 292, 316, 340, 388, PHP_HW_SMU_NONE, 6, 154, 769, PHP_HW_SMU_NONE },
    { 0x380705, PHP_SMU_FIELDS(PhpHwSmuFields380005), 51, TRUE, PHP_SMU_NO_L3, 16, 172, 188, 204, 252, 268, 284, 316, PHP_HW_SMU_NONE, 6, 154, 570, PHP_HW_SMU_NONE },
    { 0x380804, PHP_SMU_FIELDS(PhpHwSmuFields380804), 51, TRUE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, 6, 151, 551, PHP_HW_SMU_NONE },
    { 0x380805, PHP_SMU_FIELDS(PhpHwSmuFields380805), 51, TRUE, 2, 544, 16, 172, 188, 204, 252, 268, 284, 316, PHP_HW_SMU_NONE, 6, 154, 570, PHP_HW_SMU_NONE },
    { 0x380904, PHP_SMU_FIELDS(PhpHwSmuFields380904), 51, TRUE, PHP_SMU_NO_L3, 8, 169, 177, 185, 209, 217, 225, 241, PHP_HW_SMU_NONE, 6, 151, 360, PHP_HW_SMU_NONE },
    { 0x380905, PHP_SMU_FIELDS(PhpHwSmuFields380905), 51, TRUE, PHP_SMU_NO_L3, 8, 172, 180, 188, 212, 220, 228, 244, PHP_HW_SMU_NONE, 6, 154, 371, PHP_HW_SMU_NONE },
    { 0x400001, PHP_SMU_FIELDS(PhpHwSmuFields400001), 395, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, PHP_HW_SMU_NONE, 562, PHP_HW_SMU_NONE, 575 },
    { 0x400002, PHP_SMU_FIELDS(PhpHwSmuFields400002), 401, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, PHP_HW_SMU_NONE, 568, PHP_HW_SMU_NONE, 581 },
    { 0x400003, PHP_SMU_FIELDS(PhpHwSmuFields400003), 410, FALSE, PHP_SMU_NO_L3, PHP_SMU_NO_CORES, PHP_HW_SMU_NONE, 577, PHP_HW_SMU_NONE, 590 },
    { 0x400004, PHP_SMU_FIELDS(PhpHwSmuFields400005), 411, FALSE, PHP_SMU_NO_L3, 8, 200, 208, 216, 240, 248, 256, 272, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 578, PHP_HW_SMU_NONE, 591 },
    { 0x400005, PHP_SMU_FIELDS(PhpHwSmuFields400005), 411, FALSE, PHP_SMU_NO_L3, 8, 200, 208, 216, 240, 248, 256, 272, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 578, PHP_HW_SMU_NONE, 591 },
    { 0x450004, PHP_SMU_FIELDS(PhpHwSmuFields450004), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 216, 224, 232, 256, 264, 272, 288, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 665, PHP_HW_SMU_NONE, 679 },
    { 0x450005, PHP_SMU_FIELDS(PhpHwSmuFields450005), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 219, 227, 235, 259, 267, 275, 291, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 668, PHP_HW_SMU_NONE, 682 },
    { 0x4c0003, PHP_SMU_FIELDS(PhpHwSmuFields4c0003), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 510, 518, 526, 550, 558, 566, 582, PHP_HW_SMU_NONE, 26, 494, PHP_HW_SMU_NONE, 508 },
    { 0x4c0004, PHP_SMU_FIELDS(PhpHwSmuFields4c0003), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 511, 519, 527, 551, 559, 567, 583, PHP_HW_SMU_NONE, 26, 495, PHP_HW_SMU_NONE, 509 },
    { 0x4c0005, PHP_SMU_FIELDS(PhpHwSmuFields4c0003), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 511, 519, 527, 551, 559, 567, 583, PHP_HW_SMU_NONE, 26, 495, PHP_HW_SMU_NONE, 509 },
    { 0x4c0006, PHP_SMU_FIELDS(PhpHwSmuFields4c0003), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 512, 520, 528, 552, 560, 568, 584, PHP_HW_SMU_NONE, 26, 496, PHP_HW_SMU_NONE, 510 },
    { 0x4c0007, PHP_SMU_FIELDS(PhpHwSmuFields4c0007), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 513, 521, 529, 553, 561, 569, 585, PHP_HW_SMU_NONE, 26, 497, PHP_HW_SMU_NONE, 511 },
    { 0x4c0008, PHP_SMU_FIELDS(PhpHwSmuFields4c0008), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 509, 517, 525, 549, 557, 565, 581, PHP_HW_SMU_NONE, 26, 493, PHP_HW_SMU_NONE, 507 },
    { 0x4c0009, PHP_SMU_FIELDS(PhpHwSmuFields4c0009), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 8, 513, 521, 529, 553, 561, 569, 585, PHP_HW_SMU_NONE, 26, 497, PHP_HW_SMU_NONE, 511 },
    { 0x540000, PHP_SMU_FIELDS(PhpHwSmuFields540000), 59, TRUE, PHP_SMU_NO_L3, 16, 258, 274, 290, 306, 322, 338, 370, PHP_HW_SMU_NONE, 6, 254, 520, PHP_HW_SMU_NONE },
    { 0x540001, PHP_SMU_FIELDS(PhpHwSmuFields540000), 59, TRUE, PHP_SMU_NO_L3, 16, 259, 275, 291, 307, 323, 339, 371, PHP_HW_SMU_NONE, 6, 254, 521, PHP_HW_SMU_NONE },
    { 0x540002, PHP_SMU_FIELDS(PhpHwSmuFields540002), 72, TRUE, PHP_SMU_NO_L3, 16, 279, 295, 311, 327, 343, 359, 391, PHP_HW_SMU_NONE, 16, 267, 541, PHP_HW_SMU_NONE },
    { 0x540003, PHP_SMU_FIELDS(PhpHwSmuFields540003), 72, TRUE, PHP_SMU_NO_L3, 16, 287, 303, 319, 335, 351, 367, 399, PHP_HW_SMU_NONE, 16, 275, 549, PHP_HW_SMU_NONE },
    { 0x540004, PHP_SMU_FIELDS(PhpHwSmuFields540004), 78, TRUE, 2, 539, 16, 293, 309, 325, 341, 357, 373, 405, PHP_HW_SMU_NONE, 16, 281, 557, PHP_HW_SMU_NONE },
    { 0x540005, PHP_SMU_FIELDS(PhpHwSmuFields540005), 78, TRUE, PHP_SMU_NO_L3, 16, 296, 312, 328, 344, 360, 376, 408, PHP_HW_SMU_NONE, 16, 281, 560, PHP_HW_SMU_NONE },
    { 0x540100, PHP_SMU_FIELDS(PhpHwSmuFields540000), 59, TRUE, PHP_SMU_NO_L3, 8, 258, 266, 274, 282, 290, 298, 314, PHP_HW_SMU_NONE, 6, 254, 389, PHP_HW_SMU_NONE },
    { 0x540101, PHP_SMU_FIELDS(PhpHwSmuFields540000), 59, TRUE, PHP_SMU_NO_L3, 8, 259, 267, 275, 283, 291, 299, 315, PHP_HW_SMU_NONE, 6, 254, 390, PHP_HW_SMU_NONE },
    { 0x540102, PHP_SMU_FIELDS(PhpHwSmuFields540002), 72, TRUE, PHP_SMU_NO_L3, 8, 279, 287, 295, 303, 311, 319, 335, PHP_HW_SMU_NONE, 16, 267, 410, PHP_HW_SMU_NONE },
    { 0x540103, PHP_SMU_FIELDS(PhpHwSmuFields540003), 72, TRUE, PHP_SMU_NO_L3, 8, 287, 295, 303, 311, 319, 327, 343, PHP_HW_SMU_NONE, 16, 275, 418, PHP_HW_SMU_NONE },
    { 0x540104, PHP_SMU_FIELDS(PhpHwSmuFields540104), 78, TRUE, PHP_SMU_NO_L3, 8, 293, 301, 309, 317, 325, 333, 349, PHP_HW_SMU_NONE, 16, 281, 425, PHP_HW_SMU_NONE },
    { 0x540105, PHP_SMU_FIELDS(PhpHwSmuFields540005), 78, TRUE, PHP_SMU_NO_L3, 8, 296, 304, 312, 320, 328, 336, 352, PHP_HW_SMU_NONE, 16, 281, 428, PHP_HW_SMU_NONE },
    { 0x540108, PHP_SMU_FIELDS(PhpHwSmuFields540108), 79, TRUE, PHP_SMU_NO_L3, 8, 298, 306, 314, 322, 330, 338, 354, PHP_HW_SMU_NONE, 16, 283, 430, PHP_HW_SMU_NONE },
    { 0x540208, PHP_SMU_FIELDS(PhpHwSmuFields540208), 79, TRUE, PHP_SMU_NO_L3, 16, 298, 314, 330, 346, 362, 378, 410, PHP_HW_SMU_NONE, 16, 283, 562, PHP_HW_SMU_NONE },
    { 0x5c0002, PHP_SMU_FIELDS(PhpHwSmuFields5c0002), 111, TRUE, PHP_SMU_NO_L3, 96, 339, 435, 531, 627, 723, 819, 1011, PHP_HW_SMU_NONE, 10, 333, 1923, PHP_HW_SMU_NONE },
    { 0x5c0003, PHP_SMU_FIELDS(PhpHwSmuFields5c0203), 113, TRUE, PHP_SMU_NO_L3, 96, 342, 438, 534, 630, 726, 822, 1014, PHP_HW_SMU_NONE, 10, 336, 1926, PHP_HW_SMU_NONE },
    { 0x5c0102, PHP_SMU_FIELDS(PhpHwSmuFields5c0002), 111, TRUE, PHP_SMU_NO_L3, 80, 339, 419, 499, 579, 659, 739, 899, PHP_HW_SMU_NONE, 10, 333, 1659, PHP_HW_SMU_NONE },
    { 0x5c0103, PHP_SMU_FIELDS(PhpHwSmuFields5c0203), 113, TRUE, PHP_SMU_NO_L3, 80, 342, 422, 502, 582, 662, 742, 902, PHP_HW_SMU_NONE, 10, 336, 1662, PHP_HW_SMU_NONE },
    { 0x5c0202, PHP_SMU_FIELDS(PhpHwSmuFields5c0002), 111, TRUE, PHP_SMU_NO_L3, 64, 339, 403, 467, 531, 595, 659, 787, PHP_HW_SMU_NONE, 10, 333, 1395, PHP_HW_SMU_NONE },
    { 0x5c0203, PHP_SMU_FIELDS(PhpHwSmuFields5c0203), 113, TRUE, PHP_SMU_NO_L3, 64, 342, 406, 470, 534, 598, 662, 790, PHP_HW_SMU_NONE, 10, 336, 1398, PHP_HW_SMU_NONE },
    { 0x5c0302, PHP_SMU_FIELDS(PhpHwSmuFields5c0002), 111, TRUE, PHP_SMU_NO_L3, 32, 339, 371, 403, 435, 467, 499, 563, PHP_HW_SMU_NONE, 10, 333, 867, PHP_HW_SMU_NONE },
    { 0x5c0303, PHP_SMU_FIELDS(PhpHwSmuFields5c0203), 113, TRUE, PHP_SMU_NO_L3, 32, 342, 374, 406, 438, 470, 502, 566, PHP_HW_SMU_NONE, 10, 336, 870, PHP_HW_SMU_NONE },
    { 0x5c0402, PHP_SMU_FIELDS(PhpHwSmuFields5c0002), 111, TRUE, PHP_SMU_NO_L3, 16, 339, 355, 371, 387, 403, 419, 451, PHP_HW_SMU_NONE, 10, 333, 603, PHP_HW_SMU_NONE },
    { 0x5c0403, PHP_SMU_FIELDS(PhpHwSmuFields5c0203), 113, TRUE, PHP_SMU_NO_L3, 16, 342, 358, 374, 390, 406, 422, 454, PHP_HW_SMU_NONE, 10, 336, 606, PHP_HW_SMU_NONE },
    { 0x5d0008, PHP_SMU_FIELDS(PhpHwSmuFields5d0008), PHP_HW_SMU_NONE, FALSE, PHP_SMU_NO_L3, 12, 630, 642, 654, 666, 678, 690, 714, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE, 618, PHP_HW_SMU_NONE, PHP_HW_SMU_NONE },
    { 0x620105, PHP_SMU_FIELDS(PhpHwSmuFields620205), 79, TRUE, PHP_SMU_NO_L3, 8, 301, 309, 317, 325, 333, 341, 357, PHP_HW_SMU_NONE, 16, 283, 456, PHP_HW_SMU_NONE },
    { 0x620205, PHP_SMU_FIELDS(PhpHwSmuFields620205), 79, TRUE, 2, 595, 16, 301, 317, 333, 349, 365, 381, 413, PHP_HW_SMU_NONE, 16, 283, 611, PHP_HW_SMU_NONE },
    { 0x621102, PHP_SMU_FIELDS(PhpHwSmuFields620205), 79, TRUE, PHP_SMU_NO_L3, 8, 301, 309, 317, 325, 333, 341, 357, PHP_HW_SMU_NONE, 16, 283, 456, PHP_HW_SMU_NONE },
    { 0x621202, PHP_SMU_FIELDS(PhpHwSmuFields620205), 79, TRUE, 2, 595, 16, 301, 317, 333, 349, 365, 381, 413, PHP_HW_SMU_NONE, 16, 283, 611, PHP_HW_SMU_NONE },
    { 0x730204, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 16, 397, 413, 429, 445, 461, 477, 509, PHP_HW_SMU_NONE, 10, 386, 707, PHP_HW_SMU_NONE },
    { 0x730404, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 32, 397, 429, 461, 493, 525, 557, 621, PHP_HW_SMU_NONE, 10, 386, 1017, PHP_HW_SMU_NONE },
    { 0x730604, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 48, 397, 445, 493, 541, 589, 637, 733, PHP_HW_SMU_NONE, 10, 386, 1327, PHP_HW_SMU_NONE },
    { 0x730804, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 64, 397, 461, 525, 589, 653, 717, 845, PHP_HW_SMU_NONE, 10, 386, 1637, PHP_HW_SMU_NONE },
    { 0x730a04, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 80, 397, 477, 557, 637, 717, 797, 957, PHP_HW_SMU_NONE, 10, 386, 1947, PHP_HW_SMU_NONE },
    { 0x730c04, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 96, 397, 493, 589, 685, 781, 877, 1069, PHP_HW_SMU_NONE, 10, 386, 2257, PHP_HW_SMU_NONE },
    { 0x730e04, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 112, 397, 509, 621, 733, 845, 957, 1181, PHP_HW_SMU_NONE, 10, 386, 2567, PHP_HW_SMU_NONE },
    { 0x731004, PHP_SMU_FIELDS(PhpHwSmuFields730204), 139, TRUE, PHP_SMU_NO_L3, 128, 397, 525, 653, 781, 909, 1037, 1293, PHP_HW_SMU_NONE, 10, 386, 2877, PHP_HW_SMU_NONE },
};

C_ASSERT(PhHwNamedSensorMaximum <= UCHAR_MAX);
C_ASSERT(PH_HW_SMU_MAX_CORE_SLOTS <= sizeof(ULONG64) * 8 * 2);
C_ASSERT(PhHwSmuIdCore + PH_HW_SMU_MAX_CORE_SLOTS <= PhHwSmuIdDimm);
C_ASSERT(PH_HW_SMU_MAX_READINGS >= PH_HW_SMU_MAX_CORE_SLOTS * 6 + 72);
C_ASSERT(RTL_NUMBER_OF(PhpHwSmuFields620205) + 5 <= 72 && RTL_NUMBER_OF(PhpHwSmuFields400005) + 5 <= 72);
C_ASSERT(PhHwSmuIdTctl < PhHwSmuIdCoreRail && PhHwSmuIdRailSum < PhHwSmuIdSoc);
C_ASSERT(PhHwSmuIdDie < PhHwSmuIdVddp && PhHwSmuIdVoltageLimitLuvl < PhHwSmuIdFclk);
C_ASSERT(PhHwSmuIdDramWrite < PhHwSmuIdCoreRailVrm && PhHwSmuIdSmuLoad < PhHwSmuIdL3);
C_ASSERT(PhHwSmuIdCoreRail1Vrm < PhHwSmuIdFrequencyLimitGlobal && PhHwSmuIdFrequencyLimitCstateBoost < PhHwSmuIdL3);

static PCPHP_HW_SMU_LAYOUT PhpHwSmuFindLayout(
    _In_ ULONG Version
    )
{
    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSmuLayouts); i++)
    {
        if (PhpHwSmuLayouts[i].Version == Version)
        {
            // The core readings and slot mask are sized for PH_HW_SMU_MAX_CORE_SLOTS.
            assert(PhpHwSmuLayouts[i].CoreSlots <= PH_HW_SMU_MAX_CORE_SLOTS);

            if (PhpHwSmuLayouts[i].CoreSlots > PH_HW_SMU_MAX_CORE_SLOTS)
                return NULL;

            return &PhpHwSmuLayouts[i];
        }
    }

    return NULL;
}

_Success_(return)
static BOOLEAN PhpHwSmuReadFloat(
    _In_reads_bytes_(Length) PCVOID Table,
    _In_ ULONG Length,
    _In_ ULONG Index,
    _Out_ PFLOAT Value
    )
{
    FLOAT value;

    if (Index == PHP_HW_SMU_NONE || Index >= Length / sizeof(FLOAT))
        return FALSE;

    memcpy(&value, (PCSTR)Table + Index * sizeof(FLOAT), sizeof(FLOAT));

    if (!(value >= -FLT_MAX && value <= FLT_MAX))
        return FALSE;

    *Value = value;
    return TRUE;
}

static BOOLEAN PhpHwSmuPlausible(
    _In_ PHP_HW_SMU_RANGE Range,
    _In_ FLOAT Value
    )
{
    return Value >= PhpHwSmuRanges[Range].Minimum && Value <= PhpHwSmuRanges[Range].Maximum;
}

// A table value is a reading when above zero, or zero where its range takes zero.
static BOOLEAN PhpHwSmuTableValue(
    _In_ PHP_HW_SMU_RANGE Range,
    _In_ FLOAT Value
    )
{
    return Value > 0.0f || (Value == 0.0f && PhpHwSmuRanges[Range].Minimum == 0.0f);
}

static VOID PhpHwSmuAppendReading(
    _Inout_ PPH_HW_SMU_DECODE Decode,
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ ULONG Id,
    _In_ PCWSTR Name,
    _In_ ULONG Index,
    _In_opt_ PCWSTR Suffix,
    _In_ FLOAT Value
    )
{
    PPH_HW_SMU_READING reading;

    if (!(Value >= -FLT_MAX && Value <= FLT_MAX))
        return;
    if (Decode->Count >= PH_HW_SMU_MAX_READINGS)
        return;

    reading = &Decode->Readings[Decode->Count++];
    reading->Kind = Kind;
    reading->Id = Id;
    reading->Name = Name;
    reading->Index = Index;
    reading->Suffix = Suffix;
    reading->Value = Value;
}

static VOID PhpHwSmuAddReading(
    _Inout_ PPH_HW_SMU_DECODE Decode,
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ PHP_HW_SMU_RANGE Range,
    _In_ ULONG Id,
    _In_ PCWSTR Name,
    _In_ ULONG Index,
    _In_opt_ PCWSTR Suffix,
    _In_ FLOAT Value
    )
{
    if (PhpHwSmuPlausible(Range, Value))
        PhpHwSmuAppendReading(Decode, Kind, Id, Name, Index, Suffix, Value);
}

static VOID PhpHwSmuAddTableReading(
    _Inout_ PPH_HW_SMU_DECODE Decode,
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ PHP_HW_SMU_RANGE Range,
    _In_ ULONG Id,
    _In_ PCWSTR Name,
    _In_ ULONG Index,
    _In_opt_ PCWSTR Suffix,
    _In_ FLOAT Value
    )
{
    if (PhpHwSmuTableValue(Range, Value))
        PhpHwSmuAppendReading(Decode, Kind, Id, Name, Index, Suffix, Value);
}

static VOID PhpHwSmuAddField(
    _Inout_ PPH_HW_SMU_DECODE Decode,
    _In_reads_bytes_(Length) PCVOID Table,
    _In_ ULONG Length,
    _In_ ULONG Index,
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ PHP_HW_SMU_RANGE Range,
    _In_ ULONG Id,
    _In_ PCWSTR Name,
    _In_ ULONG NameIndex,
    _In_opt_ PCWSTR Suffix,
    _In_ FLOAT Scale
    )
{
    FLOAT value;

    if (PhpHwSmuReadFloat(Table, Length, Index, &value))
        PhpHwSmuAddTableReading(Decode, Kind, Range, Id, Name, NameIndex, Suffix, value * Scale);
}

// A fused-off core slot reads zero in every activity field.
static BOOLEAN PhpHwSmuCoreSlotPopulated(
    _In_ PCPHP_HW_SMU_LAYOUT Layout,
    _In_reads_bytes_(Length) PCVOID Table,
    _In_ ULONG Length,
    _In_ ULONG Slot
    )
{
    USHORT arrays[6];

    arrays[0] = Layout->CorePower;
    arrays[1] = Layout->CoreVoltage;
    arrays[2] = Layout->CoreClock;
    arrays[3] = Layout->CoreEffectiveClock;
    arrays[4] = Layout->CoreC0;
    arrays[5] = Layout->CoreCurrent;

    for (ULONG i = 0; i < RTL_NUMBER_OF(arrays); i++)
    {
        FLOAT value;

        if (arrays[i] != PHP_HW_SMU_NONE && PhpHwSmuReadFloat(Table, Length, arrays[i] + Slot, &value) && value != 0.0f)
            return TRUE;
    }

    return FALSE;
}

static ULONG PhpHwSmuSummedRail(
    _In_ ULONG Id
    )
{
    switch (Id)
    {
    case PhHwSmuIdCoreRail:
        return 0x1;
    case PhHwSmuIdSocRail:
        return 0x2;
    case PhHwSmuIdMiscRail:
        return 0x4;
    case PhHwSmuIdSrRail:
        return 0x8;
    }

    return 0;
}

// Every rail power the layout lists must read non-zero and plausible.
static VOID PhpHwSmuAddRailSum(
    _In_ PCPHP_HW_SMU_LAYOUT Layout,
    _Inout_ PPH_HW_SMU_DECODE Decode,
    _In_ ULONG First
    )
{
    ULONG listed = 0;
    ULONG read = 0;
    FLOAT sum = 0.0f;
    PCWSTR name;

    for (ULONG i = 0; i < Layout->FieldCount; i++)
    {
        if (Layout->Fields[i].Kind == PhHwNamedSensorSmuPower)
            listed |= PhpHwSmuSummedRail(Layout->Fields[i].Id);
    }

    for (ULONG i = First; i < Decode->Count; i++)
    {
        ULONG rail;

        if (Decode->Readings[i].Kind != PhHwNamedSensorSmuPower || Decode->Readings[i].Value == 0.0f)
            continue;
        if (!(rail = PhpHwSmuSummedRail(Decode->Readings[i].Id)) || (read & rail))
            continue;

        read |= rail;
        sum += Decode->Readings[i].Value;
    }

    if ((listed & 0x3) != 0x3 || read != listed)
        return;

    if (listed & 0x4)
        name = L"Core, SoC and misc rails";
    else if (listed & 0x8)
        name = L"Core, SoC and SR rails";
    else
        name = L"Core and SoC rails";

    PhpHwSmuAddTableReading(Decode, PhHwNamedSensorSmuPower, PhpHwSmuRangePower, PhHwSmuIdRailSum, name, PH_HW_SMU_NO_INDEX, NULL, sum);
}

// Slots are physical; a locked slot is named by its rank (OS core order) and published even when zero.
static VOID PhpHwSmuDecodeCores(
    _In_ PCPHP_HW_SMU_LAYOUT Layout,
    _In_reads_bytes_(Length) PCVOID Table,
    _In_ ULONG Length,
    _In_ ULONG CoreCount,
    _Inout_ PPH_HW_SMU_CORE_SLOTS CoreSlots,
    _Inout_ PPH_HW_SMU_DECODE Decode
    )
{
    ULONG64 populated[2] = { 0 };
    ULONG populatedCount = 0;
    ULONG core = 0;

    if (!Layout->CoreSlots)
        return;

    for (ULONG slot = 0; slot < Layout->CoreSlots; slot++)
    {
        if (PhpHwSmuCoreSlotPopulated(Layout, Table, Length, slot))
        {
            populated[slot / 64] |= 1ULL << (slot % 64);
            populatedCount++;
        }
    }

    if (!CoreSlots->Locked)
    {
        if (!populatedCount || populatedCount != CoreCount)
            return;

        CoreSlots->Mask[0] = populated[0];
        CoreSlots->Mask[1] = populated[1];
        CoreSlots->Locked = TRUE;
    }
    else if ((populated[0] & ~CoreSlots->Mask[0]) || (populated[1] & ~CoreSlots->Mask[1]))
    {
        if (++CoreSlots->Outliers >= PH_HW_SMU_OUTLIER_LIMIT)
        {
            CoreSlots->Locked = FALSE;
            CoreSlots->Outliers = 0;
        }

        return;
    }
    else
    {
        CoreSlots->Outliers = 0;
    }

    for (ULONG slot = 0; slot < Layout->CoreSlots; slot++)
    {
        ULONG id = PhHwSmuIdCore + core;

        if (!(CoreSlots->Mask[slot / 64] & (1ULL << (slot % 64))))
            continue;

        if (Layout->CoreTemperature != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CoreTemperature + slot, PhHwNamedSensorSmuTemperature, PhpHwSmuRangeTemperature, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1.0f);
        if (Layout->CorePower != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CorePower + slot, PhHwNamedSensorSmuPower, PhpHwSmuRangePower, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1.0f);
        if (Layout->CoreVoltage != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CoreVoltage + slot, PhHwNamedSensorSmuVoltage, PhpHwSmuRangeCoreVoltage, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1.0f);
        if (Layout->CoreCurrent != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CoreCurrent + slot, PhHwNamedSensorSmuCurrent, PhpHwSmuRangeCurrent, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1.0f);
        if (Layout->CoreClock != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CoreClock + slot, PhHwNamedSensorSmuClock, PhpHwSmuRangeCoreClock, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1000.0f);
        if (Layout->CoreCc6 != PHP_HW_SMU_NONE)
            PhpHwSmuAddField(Decode, Table, Length, Layout->CoreCc6 + slot, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, id, L"Core ", core, PHP_SMU_CORE_SUFFIX, 1.0f);

        core++;
    }
}

/**
 * Determines whether a PM table version's layout has a reading of the kind and id given. It answers for the
 * layout's fixed fields, not for the per-core or per-slot readings.
 *
 * \param Version The table version.
 * \param Kind The reading's named sensor kind.
 * \param Id The reading's id.
 * \return FALSE when the version has no layout or its layout has no such field.
 */
BOOLEAN NTAPI PhHwSmuTableHasReading(
    _In_ ULONG Version,
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ ULONG Id
    )
{
    PCPHP_HW_SMU_LAYOUT layout;

    if (!(layout = PhpHwSmuFindLayout(Version)))
        return FALSE;

    for (ULONG i = 0; i < layout->FieldCount; i++)
    {
        if (layout->Fields[i].Kind == Kind && layout->Fields[i].Id == Id)
            return TRUE;
    }

    return FALSE;
}

/**
 * Decodes a PM table; out-of-bounds, non-finite and implausible values are dropped.
 *
 * \param Version The table version.
 * \param Table The table.
 * \param Length The number of bytes copied.
 * \param CoreCount The core count of the package.
 * \param CoreSlots The per-core slot state of the session.
 * \param Decode Receives the readings, appended.
 * \return FALSE when the version has no layout.
 */
_Success_(return)
BOOLEAN NTAPI PhHwSmuDecodePmTable(
    _In_ ULONG Version,
    _In_reads_bytes_(Length) PCVOID Table,
    _In_ ULONG Length,
    _In_ ULONG CoreCount,
    _Inout_ PPH_HW_SMU_CORE_SLOTS CoreSlots,
    _Inout_ PPH_HW_SMU_DECODE Decode
    )
{
    PCPHP_HW_SMU_LAYOUT layout;
    ULONG first = Decode->Count;
    FLOAT value;

    if (CoreSlots->Layout && CoreSlots->LayoutVersion == Version)
    {
        layout = CoreSlots->Layout;
    }
    else
    {
        if (!(layout = PhpHwSmuFindLayout(Version)))
            return FALSE;

        CoreSlots->LayoutVersion = Version;
        CoreSlots->Layout = layout;
    }

    for (ULONG i = 0; i < layout->FieldCount; i++)
    {
        PCPHP_HW_SMU_FIELD field = &layout->Fields[i];
        FLOAT scale = 1.0f;

        // The tables give bandwidths in GB/s and frequency limits in GHz.
        if (field->Kind == PhHwNamedSensorSmuBandwidth || field->Kind == PhHwNamedSensorSmuClockLimit)
            scale = 1000.0f;

        PhpHwSmuAddField(
            Decode,
            Table,
            Length,
            field->Index,
            (PH_HW_NAMED_SENSOR_KIND)field->Kind,
            (PHP_HW_SMU_RANGE)field->Range,
            field->Id,
            field->Name,
            PH_HW_SMU_NO_INDEX,
            NULL,
            scale
            );
    }

    PhpHwSmuAddRailSum(layout, Decode, first);

    // Two die sensors on these families; the hotter one is the die value.
    if ((Version >> 16) == 0x5C || (Version >> 16) == 0x73)
    {
        FLOAT die[2];

        for (ULONG i = 0; i < RTL_NUMBER_OF(die); i++)
        {
            if (!PhpHwSmuReadFloat(Table, Length, 7 + i * 2, &die[i]) || !PhpHwSmuTableValue(PhpHwSmuRangeTemperature, die[i]))
                die[i] = 0.0f;
        }

        value = max(die[0], die[1]);
        PhpHwSmuAddTableReading(Decode, PhHwNamedSensorSmuTemperature, PhpHwSmuRangeTemperature, PhHwSmuIdDie, L"Die (average)", PH_HW_SMU_NO_INDEX, NULL, value);
    }

    if (layout->Fit != PHP_HW_SMU_NONE)
    {
        FLOAT limit;
        FLOAT fit;

        if (PhpHwSmuReadFloat(Table, Length, layout->Fit, &limit) &&
            PhpHwSmuReadFloat(Table, Length, layout->Fit + 1, &fit) &&
            limit != 0.0f &&
            fit != 0.0f)
        {
            value = fit * 100.0f / limit;
            PhpHwSmuAddTableReading(Decode, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, PhHwSmuIdFitLimit, L"FIT limit", PH_HW_SMU_NO_INDEX, NULL, value);
        }
    }

    if (layout->ProchotResidency != PHP_HW_SMU_NONE)
        PhpHwSmuAddField(Decode, Table, Length, layout->ProchotResidency, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, PhHwSmuIdProchot, L"PROCHOT", PH_HW_SMU_NO_INDEX, NULL, 1.0f);
    if (layout->Mp5Load != PHP_HW_SMU_NONE)
        PhpHwSmuAddField(Decode, Table, Length, layout->Mp5Load, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, PhHwSmuIdMp5Load, L"MP5 firmware load", PH_HW_SMU_NO_INDEX, NULL, 1.0f);
    if (layout->SmuLoad != PHP_HW_SMU_NONE)
        PhpHwSmuAddField(Decode, Table, Length, layout->SmuLoad, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, PhHwSmuIdSmuLoad, L"SMU firmware load", PH_HW_SMU_NO_INDEX, NULL, 1.0f);

    if (PhpHwSmuReadFloat(Table, Length, layout->Mclk, &value) && PhpHwSmuTableValue(PhpHwSmuRangeFabricClock, value))
    {
        if (layout->MclkIsDdr)
        {
            Decode->MemoryClock = value;
            Decode->MemoryClockValid = TRUE;
        }
        else
        {
            PhpHwSmuAddTableReading(Decode, PhHwNamedSensorSmuMemoryClock, PhpHwSmuRangeFabricClock, PhHwSmuIdMclk, L"MCLK", PH_HW_SMU_NO_INDEX, NULL, value);
        }
    }

    for (ULONG i = 0; i < layout->L3Count; i++)
    {
        PhpHwSmuAddField(Decode, Table, Length, layout->L3Temperature + i, PhHwNamedSensorSmuTemperature, PhpHwSmuRangeTemperature, PhHwSmuIdL3 + i, L"L3 ", i, NULL, 1.0f);
    }

    PhpHwSmuDecodeCores(layout, Table, Length, CoreCount, CoreSlots, Decode);

    return TRUE;
}

// HSMP GET commands read every pass, but for those whose answer the collector keeps; none takes an argument.
CONST UCHAR PhHwSmuHsmpCommands[] =
{
    PH_HW_HSMP_GET_SOCKET_POWER,
    PH_HW_HSMP_GET_SOCKET_POWER_LIMIT,
    PH_HW_HSMP_GET_SOCKET_POWER_LIMIT_MAX,
    PH_HW_HSMP_GET_FCLK_MCLK,
    PH_HW_HSMP_GET_CCLK_THROTTLE_LIMIT,
    PH_HW_HSMP_GET_C0_PERCENT,
    PH_HW_HSMP_GET_DDR_BANDWIDTH,
    PH_HW_HSMP_GET_TEMP_MONITOR,
    PH_HW_HSMP_GET_SOCKET_FREQ_LIMIT,
    PH_HW_HSMP_GET_RAILS_SVI,
    PH_HW_HSMP_GET_SOCKET_FMAX_FMIN,
};

CONST ULONG PhHwSmuHsmpCommandCount = RTL_NUMBER_OF(PhHwSmuHsmpCommands);
C_ASSERT(RTL_NUMBER_OF(PhHwSmuHsmpCommands) <= PH_HW_HSMP_MAX_COMMANDS);
C_ASSERT(PH_HW_HSMP_MAX_COMMANDS <= sizeof(ULONG) * 8);

/**
 * Decodes an HSMP DIMM response, named by the DIMM address it echoes (mode 1: sensor [6], DIMM in the channel [4],
 * UMC [3:0]); the channel is the SP5 package channel letter of the UMC.
 *
 * \param Opcode PH_HW_HSMP_GET_DIMM_THERMAL or PH_HW_HSMP_GET_DIMM_POWER.
 * \param Response The first response word.
 * \param Decode Receives the reading, appended.
 */
VOID NTAPI PhHwSmuDecodeHsmpDimm(
    _In_ ULONG Opcode,
    _In_ ULONG Response,
    _Inout_ PPH_HW_SMU_DECODE Decode
    )
{
    static CONST PCWSTR channels[PH_HW_HSMP_DIMM_CHANNELS] =
    {
        L"Channel C DIMM ", L"Channel E DIMM ", L"Channel F DIMM ", L"Channel A DIMM ", L"Channel B DIMM ", L"Channel D DIMM ",
        L"Channel I DIMM ", L"Channel K DIMM ", L"Channel L DIMM ", L"Channel G DIMM ", L"Channel H DIMM ", L"Channel J DIMM ",
    };
    static CONST PCWSTR sensors[2] = { L" TS0", L" TS1" };
    ULONG address = Response & 0xFF;
    ULONG umc = address & 0xF;
    ULONG raw;
    LONG temperature;

    if (!(address & 0x80) || umc >= PH_HW_HSMP_DIMM_CHANNELS)
        return;

    switch (Opcode)
    {
    case PH_HW_HSMP_GET_DIMM_THERMAL: // 11-bit two's complement [31:21], quarter degrees
        raw = (Response >> 21) & 0x7FF;
        temperature = (LONG)raw;
        if (raw > 0x3FF)
            temperature -= 0x800;
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuTemperature, PhpHwSmuRangeTemperature, PhHwSmuIdDimm + address, channels[umc], (address >> 4) & 1, sensors[(address >> 6) & 1], (FLOAT)temperature * 0.25f);
        break;
    case PH_HW_HSMP_GET_DIMM_POWER: // mW [31:17]
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuPower, PhpHwSmuRangePower, PhHwSmuIdDimm + address, channels[umc], (address >> 4) & 1, NULL, (FLOAT)(Response >> 17) / 1000.0f);
        break;
    }
}

/**
 * Decodes an HSMP GET response in the units of the HSMP interface.
 *
 * \param Opcode The command.
 * \param Response The first two response words.
 * \param Decode Receives the readings, appended.
 */
VOID NTAPI PhHwSmuDecodeHsmp(
    _In_ ULONG Opcode,
    _In_reads_(2) PCULONG Response,
    _Inout_ PPH_HW_SMU_DECODE Decode
    )
{
    ULONG value = Response[0];

    switch (Opcode)
    {
    case PH_HW_HSMP_GET_SOCKET_POWER: // mW
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuPower, PhpHwSmuRangePower, PhHwSmuIdSocket, L"Socket", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value / 1000.0f);
        break;
    case PH_HW_HSMP_GET_SOCKET_POWER_LIMIT: // mW
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuPowerLimit, PhpHwSmuRangePowerLimit, PhHwSmuIdSocket, L"Socket limit", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value / 1000.0f);
        break;
    case PH_HW_HSMP_GET_SOCKET_POWER_LIMIT_MAX: // mW
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuPowerLimit, PhpHwSmuRangePowerLimit, PhHwSmuIdSocketMax, L"Socket limit (max)", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value / 1000.0f);
        break;
    case PH_HW_HSMP_GET_FCLK_MCLK: // MHz, MHz
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuClock, PhpHwSmuRangeFabricClock, PhHwSmuIdFclk, L"Fabric (FCLK)", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value);

        if (PhpHwSmuPlausible(PhpHwSmuRangeFabricClock, (FLOAT)Response[1]))
        {
            Decode->MemoryClock = (FLOAT)Response[1];
            Decode->MemoryClockValid = TRUE;
        }
        break;
    case PH_HW_HSMP_GET_CCLK_THROTTLE_LIMIT: // MHz
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuClockLimit, PhpHwSmuRangeFabricClock, PhHwSmuIdThrottleLimit, L"Core throttle limit", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value);
        break;
    case PH_HW_HSMP_GET_C0_PERCENT: // percent
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuResidency, PhpHwSmuRangePercent, PhHwSmuIdSocketC0, L"Socket C0", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value);
        break;
    case PH_HW_HSMP_GET_DDR_BANDWIDTH: // max [31:20] GB/s, used [19:8] GB/s, percent [7:0]
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuMemoryLoad, PhpHwSmuRangePercent, PhHwSmuIdDramBandwidth, L"DRAM bandwidth", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)(value & 0xFF));
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuBandwidth, PhpHwSmuRangeBandwidth, PhHwSmuIdDramBandwidthMax, L"DRAM bandwidth (max)", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)(value >> 20) * 1000.0f);
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuBandwidth, PhpHwSmuRangeBandwidth, PhHwSmuIdDramBandwidthUsed, L"DRAM bandwidth (used)", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)((value >> 8) & 0xFFF) * 1000.0f);
        break;
    case PH_HW_HSMP_GET_TEMP_MONITOR: // integer [15:8], eighths [7:5]
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuTemperature, PhpHwSmuRangeTemperature, PhHwSmuIdSocket, L"Socket", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)((value >> 5) & 0x7FF) * 0.125f);
        break;
    case PH_HW_HSMP_GET_SOCKET_FREQ_LIMIT: // MHz [31:16], source [15:0]
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuClockLimit, PhpHwSmuRangeFabricClock, PhHwSmuIdSocketFrequencyLimit, L"Socket frequency limit", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)(value >> 16));
        Decode->FrequencyLimitSources = value & 0xFFFF;
        Decode->FrequencyLimitSourcesValid = TRUE;
        break;
    case PH_HW_HSMP_GET_RAILS_SVI: // mW
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuPower, PhpHwSmuRangePower, PhHwSmuIdSviRails, L"SVI rails", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)value / 1000.0f);
        break;
    case PH_HW_HSMP_GET_SOCKET_FMAX_FMIN: // fmax [31:16], fmin [15:0], MHz
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuClockLimit, PhpHwSmuRangeFabricClock, PhHwSmuIdFmax, L"Socket Fmax", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)(value >> 16));
        PhpHwSmuAddReading(Decode, PhHwNamedSensorSmuClockLimit, PhpHwSmuRangeFabricClock, PhHwSmuIdFmin, L"Socket Fmin", PH_HW_SMU_NO_INDEX, NULL, (FLOAT)(value & 0xFFFF));
        break;
    }
}
