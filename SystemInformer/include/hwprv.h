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

#ifndef PH_HWPRV_H
#define PH_HWPRV_H

#include <hwsmu.h>

// begin_phapppub
#define PH_HW_CAP_CORE_TEMP 0x00000001
#define PH_HW_CAP_PACKAGE_TEMP 0x00000002
#define PH_HW_CAP_CCD_TEMP 0x00000004
#define PH_HW_CAP_EFFECTIVE_CLOCK 0x00000008
#define PH_HW_CAP_MULTIPLIER 0x00000010
#define PH_HW_CAP_VOLTAGE 0x00000020
#define PH_HW_CAP_THROTTLE 0x00000040
#define PH_HW_CAP_RAPL_PACKAGE 0x00000080
#define PH_HW_CAP_RAPL_CORE 0x00000100
#define PH_HW_CAP_RAPL_DRAM 0x00000200
#define PH_HW_CAP_RAPL_PSYS 0x00000400
#define PH_HW_CAP_ACTIVE_CLOCK 0x00000800
#define PH_HW_CAP_MEMORY_CLOCK 0x00001000
#define PH_HW_CAP_MEMORY_BANDWIDTH 0x00002000
#define PH_HW_CAP_CORES_TEMP 0x00004000 // Intel PP0 (IA cores) domain
#define PH_HW_CAP_GRAPHICS_TEMP 0x00008000 // Intel PP1 (graphics) domain
#define PH_HW_CAP_POWER_LIMIT1 0x00010000
#define PH_HW_CAP_POWER_LIMIT2 0x00020000
#define PH_HW_CAP_CHIPSET_TEMP 0x00040000
#define PH_HW_CAP_DIMM_TEMP 0x00080000
#define PH_HW_CAP_UNCORE_CLOCK 0x00100000
#define PH_HW_CAP_TPMI_POWER 0x00200000 // TPMI RAPL domains not mapped to a package, PMT temperatures
#define PH_HW_CAP_SMU 0x00400000 // AMD SMU PM table and HSMP sensors
#define PH_HW_CAP_FAN_SPEED 0x00800000 // ACPI fan (PNP0C0B), EC fan speeds and flow meters
#define PH_HW_CAP_MEMORY_TIMINGS 0x01000000 // AMD UMC, Intel MCHBAR timings
#define PH_HW_CAP_DIMM_VOLTAGE 0x02000000 // DDR5 PMIC set points
#define PH_HW_CAP_DIMM_PMIC 0x04000000 // DDR5 PMIC telemetry
#define PH_HW_CAP_ACPI_TEMP 0x08000000 // Intel DPTF participant, EC and ATK0110 temperatures, ATK0110 voltages
#define PH_HW_CAP_FAN_CONTROL 0x10000000 // ACPI fine-grain fan control
#define PH_HW_CAP_ACPI_POWER 0x20000000 // ACPI000D power meters
#define PH_HW_CAP_RESIDENCY 0x40000000 // Intel LPIT S0ix and MMIO RAPL power-limited residency
#define PH_HW_CAP_PLATFORM_LIMITS 0x80000000 // Intel PL4 and platform (PSYS) PL1/PL2

#define PH_HW_THROTTLE_THERMAL 0x00000001
#define PH_HW_THROTTLE_PROCHOT 0x00000002
#define PH_HW_THROTTLE_CRITICAL 0x00000004
#define PH_HW_THROTTLE_POWER_LIMIT 0x00000008
#define PH_HW_THROTTLE_PL1 0x00000010 // Intel core perf limit reasons from here
#define PH_HW_THROTTLE_PL2 0x00000020
#define PH_HW_THROTTLE_VR_THERMAL 0x00000040
#define PH_HW_THROTTLE_VR_CURRENT 0x00000080 // VR TDC
#define PH_HW_THROTTLE_ELECTRICAL 0x00000100 // EDP, other
#define PH_HW_THROTTLE_MAX_TURBO 0x00000200 // multi-core turbo limit
#define PH_HW_THROTTLE_TURBO_ATTENUATION 0x00000400
#define PH_HW_THROTTLE_RUNNING_AVERAGE_THERMAL 0x00000800
#define PH_HW_THROTTLE_RESIDENCY 0x00001000 // residency-state regulation
#define PH_HW_THROTTLE_GRAPHICS 0x00002000 // Haswell/Broadwell: graphics driver
#define PH_HW_THROTTLE_AUTONOMOUS 0x00004000 // Haswell/Broadwell: utilization-based frequency control
#define PH_HW_THROTTLE_DRAM_POWER_LIMIT 0x00008000
#define PH_HW_THROTTLE_INEFFICIENT 0x00010000
#define PH_HW_THROTTLE_FUSE_LIMIT 0x00020000
#define PH_HW_THROTTLE_COMPANION_DIE 0x00040000 // Intel die-level limit reasons from here
#define PH_HW_THROTTLE_RAS 0x00080000
#define PH_HW_THROTTLE_OUT_OF_BAND 0x00100000
#define PH_HW_THROTTLE_QOS 0x00200000
#define PH_HW_THROTTLE_FREQUENCY_CAP 0x00400000

#define PH_HW_MAX_CCD 16
#define PH_HW_TEMPERATURE_FORMAT_COUNT 2

typedef struct _PH_HW_CPU_SENSOR
{
    PROCESSOR_NUMBER ProcessorNumber;
    ULONG CoreIndex;
    ULONG PackageIndex;
    ULONG Valid; // PH_HW_CAP_* bits whose values are current
    FLOAT Temperature;
    FLOAT EffectiveMhz; // APERF over the sample interval, including idle time
    FLOAT Multiplier;
    FLOAT Voltage;
    ULONG ThrottleFlags;
    FLOAT ActiveMhz; // P0 frequency scaled by APERF/MPERF, excluding idle time
} PH_HW_CPU_SENSOR, *PPH_HW_CPU_SENSOR;

typedef enum _PH_HW_MEMORY_TIMING
{
    PhHwMemoryTimingRcdWrite, // tRCD, write
    PhHwMemoryTimingCwl,
    PhHwMemoryTimingRtp,
    PhHwMemoryTimingWr,
    PhHwMemoryTimingRrdS,
    PhHwMemoryTimingRrdL,
    PhHwMemoryTimingFaw,
    PhHwMemoryTimingWtrS,
    PhHwMemoryTimingWtrL,
    PhHwMemoryTimingRfc2,
    PhHwMemoryTimingRfc4,
    PhHwMemoryTimingRfcSb,
    PhHwMemoryTimingRefi,
    PhHwMemoryTimingXp,
    PhHwMemoryTimingCke,
    PhHwMemoryTimingCpded,
    PhHwMemoryTimingRdRdSc, // read to read: same chip select
    PhHwMemoryTimingRdRdScL, // same chip select and bank group
    PhHwMemoryTimingRdRdDlr, // different logical rank
    PhHwMemoryTimingRdRdSd, // different rank of one DIMM
    PhHwMemoryTimingRdRdDd, // different DIMM
    PhHwMemoryTimingWrWrSc,
    PhHwMemoryTimingWrWrScL,
    PhHwMemoryTimingWrWrDlr,
    PhHwMemoryTimingWrWrSd,
    PhHwMemoryTimingWrWrDd,
    PhHwMemoryTimingRdWrSc,
    PhHwMemoryTimingRdWrScL,
    PhHwMemoryTimingRdWrDlr,
    PhHwMemoryTimingRdWrSd,
    PhHwMemoryTimingRdWrDd,
    PhHwMemoryTimingWrRdSc,
    PhHwMemoryTimingWrRdScL,
    PhHwMemoryTimingWrRdDlr,
    PhHwMemoryTimingWrRdSd,
    PhHwMemoryTimingWrRdDd,
    PhHwMemoryTimingRdWr, // one value for every case
    PhHwMemoryTimingWrRd, // one value for every case but a different logical rank
    PhHwMemoryTimingWrPre, // write to precharge
    PhHwMemoryTimingXpDll,
    PhHwMemoryTimingRdPden,
    PhHwMemoryTimingWrPden,
    PhHwMemoryTimingPrPden,
    PhHwMemoryTimingXsr,
    PhHwMemoryTimingXsDll,
    PhHwMemoryTimingRfcPb,
    PhHwMemoryTimingMaximum
} PH_HW_MEMORY_TIMING;

// The cycle counts are in memory clock cycles.
typedef struct _PH_HW_MEMORY_TIMINGS
{
    ULONG CasLatency;
    ULONG RasToCasDelay; // tRCD, read
    ULONG RowPrecharge; // tRP
    ULONG RowActive; // tRAS
    ULONG RowCycle; // tRC, 0 when the controller has none
    ULONG RefreshCycle; // tRFC, 0 when unknown
    ULONG CommandRate; // 1, 2 or 3; 0 when the controller has none
    BOOLEAN GearDownValid;
    BOOLEAN GearDown;
    ULONG Secondary[PhHwMemoryTimingMaximum]; // memory clock cycles; 0 when the controller has none
} PH_HW_MEMORY_TIMINGS, *PPH_HW_MEMORY_TIMINGS;

typedef struct _PH_HW_PACKAGE_SENSOR
{
    ULONG Valid; // PH_HW_CAP_* bits whose values are current
    FLOAT Temperature;
    FLOAT TjMax;
    FLOAT MaxCoreTemperature;
    FLOAT PackagePower;
    FLOAT CorePower;
    FLOAT DramPower;
    FLOAT PlatformPower;
    FLOAT PowerLimit;
    FLOAT BaseMhz;
    FLOAT BusMhz;
    ULONG ThrottleFlags;
    ULONG CcdValidMask;
    FLOAT CcdTemperature[PH_HW_MAX_CCD];
    FLOAT MemoryClockMhz; // MEMCLK at the nominal 100 MHz reference clock
    FLOAT MemoryDataRate; // MT/s
    PH_CIRCULAR_BUFFER_FLOAT TemperatureHistory;
    PH_CIRCULAR_BUFFER_FLOAT PackagePowerHistory;
    ULONG MemoryGear; // 1, 2 or 4; 0 when the platform reports none
    FLOAT MemoryReadBandwidth; // MB/s (10^6 bytes)
    FLOAT MemoryWriteBandwidth; // MB/s (10^6 bytes)
    FLOAT CoresTemperature;
    FLOAT GraphicsTemperature;
    FLOAT ActivePowerLimit1; // the lower of the MSR and MMIO limits
    FLOAT ActivePowerLimit2;
    PH_HW_MEMORY_TIMINGS MemoryTimings;
} PH_HW_PACKAGE_SENSOR, *PPH_HW_PACKAGE_SENSOR;
// end_phapppub

extern PH_CIRCULAR_BUFFER_FLOAT PhHwCpuTemperatureHistory;
extern PH_CIRCULAR_BUFFER_FLOAT PhHwCpuPowerHistory;
extern FLOAT PhHwCpuTemperature;
extern FLOAT PhHwCpuPower;

extern PH_PROVIDER_REGISTRATION PhHwProviderRegistration;

VOID PhHwProviderInitialization(
    VOID
    );

_Function_class_(PH_PROVIDER_FUNCTION)
VOID PhHwProviderUpdate(
    _In_ PVOID Object
    );

VOID PhHwProviderUpdateHistory(
    VOID
    );

VOID PhHwProviderRefresh(
    VOID
    );

#define PH_HW_NAMED_SENSOR_NAME_LENGTH 48
#define PH_HW_PMIC_RAILS 3 // VDD (SWA), VDDQ (SWB), VPP (SWC)

// A sensor whose name comes from the hardware (SMBIOS locators, TPMI topology, SMU table layouts).
typedef struct _PH_HW_NAMED_SENSOR
{
    PH_HW_NAMED_SENSOR_KIND Kind;
    ULONG PackageIndex; // the component
    ULONG Id; // unique within the kind and package; orders the sensors
    BOOLEAN Active; // FALSE once dropped for the session
    BOOLEAN Valid; // Value is current
    FLOAT Value;
    WCHAR Name[PH_HW_NAMED_SENSOR_NAME_LENGTH];
} PH_HW_NAMED_SENSOR, *PPH_HW_NAMED_SENSOR;

_Ret_maybenull_
PPH_HW_NAMED_SENSOR PhHwCopyNamedSensors(
    _Out_ PULONG Count
    );

_Success_(return)
BOOLEAN PhHwGetNamedSensorValue(
    _In_ PH_HW_NAMED_SENSOR_KIND Kind,
    _In_ ULONG PackageIndex,
    _In_ ULONG Id,
    _Out_ PFLOAT Value
    );

// A sensor published by a hardware sensor source (PhRegisterHardwareSensorSource).
typedef struct _PH_HW_SOURCE_SENSOR
{
    ULONG SourceId; // registration order, never reused
    ULONG ComponentId;
    PPH_STRING ComponentName;
    ULONG Type; // PH_HW_SENSOR_TYPE
    ULONG SensorId;
    PPH_STRING SensorName;
    ULONG Flags; // PH_HW_SENSOR_REPORT_*
    FLOAT Value;
    BOOLEAN Current; // reported in the last update or the one running
    const GUID* ComponentClass; // the device setup class of the component's icon; NULL when the source gave none
} PH_HW_SOURCE_SENSOR, *PPH_HW_SOURCE_SENSOR;
typedef const PH_HW_SOURCE_SENSOR* PCPH_HW_SOURCE_SENSOR;

_Function_class_(PH_HW_SOURCE_SENSOR_CALLBACK)
typedef VOID (NTAPI PH_HW_SOURCE_SENSOR_CALLBACK)(
    _In_ PCPH_HW_SOURCE_SENSOR Sensor,
    _In_opt_ PVOID Context
    );
typedef PH_HW_SOURCE_SENSOR_CALLBACK *PPH_HW_SOURCE_SENSOR_CALLBACK;

VOID PhHwEnumerateSourceSensors(
    _In_ PPH_HW_SOURCE_SENSOR_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

VOID PhHwSweepSensorSources(
    VOID
    );

ULONG PhHwGetCpuValues(
    _Out_ PFLOAT Temperature,
    _Out_ PFLOAT Power
    );

ULONG PhHwGetCpuValidMask(
    VOID
    );

VOID PhHwWriteDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    );

VOID PhHwWriteSourceDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    );

VOID PhHwWriteBridgeDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    );

BOOLEAN PhHwSensorsProbed(
    VOID
    );

// begin_phapppub
typedef enum _PH_HW_COMPONENT_KIND
{
    PhHwComponentCpu, // one per package
    PhHwComponentMemory, // one per package
    PhHwComponentChipset,
    PhHwComponentSystem,
    PhHwComponentWindows, // Windows performance counters
    PhHwComponentSource, // published by a hardware sensor source
    PhHwComponentMaximum
} PH_HW_COMPONENT_KIND;

typedef enum _PH_HW_SENSOR_GROUP
{
    PhHwGroupTemperatures,
    PhHwGroupPowers,
    PhHwGroupLimits,
    PhHwGroupClocks,
    PhHwGroupBandwidth,
    PhHwGroupActiveClocks,
    PhHwGroupMultipliers,
    PhHwGroupVoltages,
    PhHwGroupCurrents,
    PhHwGroupResidency,
    PhHwGroupFans,
    PhHwGroupControls,
    PhHwGroupThrottling,
    PhHwGroupActivity,
    PhHwGroupNoise,
    PhHwGroupStates,
    PhHwGroupDurations,
    PhHwGroupEnergy,
    PhHwGroupFlows,
    PhHwGroupPressures,
    PhHwGroupConductivity,
    PhHwGroupMaximum
} PH_HW_SENSOR_GROUP;

typedef enum _PH_HW_SENSOR_UNIT
{
    PhHwUnitTemperature, // degrees Celsius
    PhHwUnitPower, // watts
    PhHwUnitClock, // MHz
    PhHwUnitDataRate, // MT/s
    PhHwUnitMultiplier,
    PhHwUnitVoltage, // volts
    PhHwUnitThrottle, // ThrottleFlags
    PhHwUnitBandwidth, // MB/s (10^6 bytes)
    PhHwUnitGear,
    PhHwUnitCurrent, // amperes
    PhHwUnitFan, // RPM
    PhHwUnitPercent,
    PhHwUnitRatio,
    PhHwUnitSoundLevel, // dB
    PhHwUnitState, // 0 no, 1 yes
    PhHwUnitDuration, // hours
    PhHwUnitEnergy, // watt-hours
    PhHwUnitFlow, // litres per hour
    PhHwUnitPressure, // bar
    PhHwUnitConductivity, // microsiemens per centimetre
    PhHwUnitMaximum
} PH_HW_SENSOR_UNIT;

// Valid only during the callback. (ComponentKey, Group, SensorKey) is unique per enumeration.
typedef struct _PH_HW_SENSOR_ENTRY
{
    PH_HW_COMPONENT_KIND ComponentKind;
    ULONG ComponentIndex; // package index; the source's ComponentId for PhHwComponentSource; 0 otherwise
    ULONG SourceId; // PhHwComponentSource only, 0 otherwise
    ULONG64 ComponentKey; // identifies and orders components for the session
    PPH_STRING ComponentName;
    PH_HW_SENSOR_GROUP Group;
    PH_HW_SENSOR_UNIT Unit;
    ULONG64 SensorKey; // identifies and orders sensors within (component, group) for the session
    PPH_STRING SensorName;
    ULONG Capability; // PH_HW_CAP_* of a core sensor, 0 for named and source sensors
    BOOLEAN Current; // Value is from the last update
    BOOLEAN History; // the sensors window keeps a graph
    FLOAT Value; // in the unit of Unit; temperatures in Celsius
    ULONG ThrottleFlags; // PH_HW_THROTTLE_*, PhHwUnitThrottle only
    const GUID* ComponentClass; // a source's device setup class for the component's icon; NULL otherwise
} PH_HW_SENSOR_ENTRY, *PPH_HW_SENSOR_ENTRY;
typedef const PH_HW_SENSOR_ENTRY* PCPH_HW_SENSOR_ENTRY;

_Function_class_(PH_HW_SENSOR_ENUM_CALLBACK)
typedef VOID (NTAPI PH_HW_SENSOR_ENUM_CALLBACK)(
    _In_ PCPH_HW_SENSOR_ENTRY Entry,
    _In_opt_ PVOID Context
    );
typedef PH_HW_SENSOR_ENUM_CALLBACK *PPH_HW_SENSOR_ENUM_CALLBACK;

// Any thread. The callback may run under a provider lock: it must not call PhHwEnumerateSensors,
// PhHwSourceSensorsPresent, PhHwGetSensorsUnavailableReason or PhHwCreateReport, or register or
// unregister a sensor source.
PHAPPAPI
VOID
NTAPI
PhHwEnumerateSensors(
    _In_ PPH_HW_SENSOR_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHAPPAPI
_Ret_maybenull_
PCPH_STRINGREF
NTAPI
PhHwGetSensorsUnavailableReason(
    VOID
    );

PHAPPAPI
BOOLEAN
NTAPI
PhHwCounterSensorsPresent(
    VOID
    );

PHAPPAPI
BOOLEAN
NTAPI
PhHwSourceSensorsPresent(
    VOID
    );

PHAPPAPI
PPH_STRING
NTAPI
PhHwCreateReport(
    _In_opt_ PCPH_STRINGREF Sensors
    );

// The hottest package temperature (Celsius) and the total package power (watts) at each system
// history sample, 0 where there was no reading. The buffers live as long as the process.
PHAPPAPI
_Success_(return)
BOOLEAN
NTAPI
PhHwGetCpuHistory(
    _Out_ PPH_CIRCULAR_BUFFER_FLOAT* TemperatureHistory,
    _Out_ PPH_CIRCULAR_BUFFER_FLOAT* PowerHistory
    );

typedef struct _PH_HW_SENSOR_HISTORY_INFO
{
    PH_HW_COMPONENT_KIND ComponentKind;
    ULONG ComponentIndex;
    ULONG SourceId;
    PH_HW_SENSOR_UNIT Unit;
    PPH_STRING ComponentName; // referenced, may be NULL; the caller dereferences
    PPH_STRING SensorName; // referenced, may be NULL; the caller dereferences
    BOOLEAN Listed; // listed in the last run
} PH_HW_SENSOR_HISTORY_INFO, *PPH_HW_SENSOR_HISTORY_INFO;

// Copies a sensor's history, most recent first: Values[i] (NaN where there was no reading) and
// Times[i] (the system time of that run) are the same run. A throttle sensor's values are its
// PH_HW_THROTTLE_* flags, which a FLOAT holds exactly.
PHAPPAPI
_Success_(return)
BOOLEAN
NTAPI
PhHwCopySensorHistory(
    _In_ ULONG64 ComponentKey,
    _In_ PH_HW_SENSOR_GROUP Group,
    _In_ ULONG64 SensorKey,
    _In_ ULONG MaximumCount,
    _Out_writes_to_(MaximumCount, *Count) PFLOAT Values,
    _Out_writes_to_opt_(MaximumCount, *Count) PLARGE_INTEGER Times,
    _Out_ PULONG Count,
    _Out_opt_ PPH_HW_SENSOR_HISTORY_INFO Info
    );

// Called under the history lock (shared): must not call PhHwCopySensorHistory or
// PhHwEnumerateSensorHistories.
_Function_class_(PH_HW_SENSOR_HISTORY_ENUM_CALLBACK)
typedef VOID (NTAPI PH_HW_SENSOR_HISTORY_ENUM_CALLBACK)(
    _In_ ULONG64 ComponentKey,
    _In_ PH_HW_SENSOR_GROUP Group,
    _In_ ULONG64 SensorKey,
    _In_ BOOLEAN Listed,
    _In_opt_ PVOID Context
    );
typedef PH_HW_SENSOR_HISTORY_ENUM_CALLBACK *PPH_HW_SENSOR_HISTORY_ENUM_CALLBACK;

PHAPPAPI
VOID
NTAPI
PhHwEnumerateSensorHistories(
    _In_ PPH_HW_SENSOR_HISTORY_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

// The number of samples each sensor's history holds.
PHAPPAPI
ULONG
NTAPI
PhHwGetSensorHistorySlots(
    VOID
    );
// end_phapppub

BOOLEAN PhHwSensorScalesToCpuLimit(
    _In_ PCPH_HW_SENSOR_ENTRY Entry
    );

PCWSTR PhHwGetSensorGroupName(
    _In_ PH_HW_SENSOR_GROUP Group
    );

BOOLEAN PhHwIsSensorGroupPerProcessor(
    _In_ PH_HW_SENSOR_GROUP Group
    );

_Ret_maybenull_
PPH_STRING PhHwFormatSensorValue(
    _In_ PH_HW_SENSOR_UNIT Unit,
    _In_ FLOAT Value
    );

PPH_STRING PhHwFormatThrottleFlags(
    _In_ ULONG ThrottleFlags
    );

PPH_STRING PhHwFormatSensorsText(
    VOID
    );

#define PHP_HW_ENUM_NO_NAMES 0x1 // entry names are NULL

VOID PhpHwEnumerateSensorsEx(
    _In_ PPH_HW_SENSOR_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context,
    _In_ ULONG Flags
    );

VOID PhpHwHistoryAppend(
    VOID
    );

VOID PhpHwHistoryWriteDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    );

// begin_phapppub
PHAPPAPI
BOOLEAN
NTAPI
PhHwSensorsEnabled(
    VOID
    );

PHAPPAPI
BOOLEAN
NTAPI
PhHwSensorsAvailable(
    VOID
    );

PHAPPAPI
ULONG
NTAPI
PhHwGetCapabilities(
    VOID
    );

PHAPPAPI
PPH_HW_CPU_SENSOR
NTAPI
PhHwGetCpuSensor(
    _In_ ULONG Index
    );

PHAPPAPI
PPH_HW_PACKAGE_SENSOR
NTAPI
PhHwGetPackageSensor(
    _In_ ULONG Index
    );

PHAPPAPI
ULONG
NTAPI
PhHwGetPackageCount(
    VOID
    );

PHAPPAPI
FLOAT
NTAPI
PhHwGetCpuTemperatureLimit(
    VOID
    );

_Success_(return)
PHAPPAPI
BOOLEAN
NTAPI
PhHwGetChipsetTemperature(
    _Out_ PFLOAT Celsius
    );

PHAPPAPI
VOID
NTAPI
PhHwFormatTemperature(
    _In_ FLOAT Celsius,
    _In_ USHORT Precision,
    _Out_writes_(PH_HW_TEMPERATURE_FORMAT_COUNT) PPH_FORMAT Format
    );
// end_phapppub

#endif
