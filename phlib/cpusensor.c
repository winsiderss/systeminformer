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

#include <cpusensor.h>

static BOOLEAN PhpCpuIdentityIsVendor(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_reads_bytes_(12) PCSTR Vendor
    )
{
    return RtlEqualMemory(Identity->Vendor, Vendor, sizeof(Identity->Vendor));
}

static BOOLEAN PhpCpuIdentityIsModel(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ USHORT Family,
    _In_reads_(Count) PCUCHAR Models,
    _In_ ULONG Count
    )
{
    if (Identity->DisplayFamily != Family)
        return FALSE;

    for (ULONG i = 0; i < Count; i++)
    {
        if (Identity->DisplayModel == Models[i])
            return TRUE;
    }

    return FALSE;
}

static BOOLEAN PhpCpuIdentityIsModelRange(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ USHORT Family,
    _In_ UCHAR FirstModel,
    _In_ UCHAR LastModel
    )
{
    return Identity->DisplayFamily == Family &&
        Identity->DisplayModel >= FirstModel &&
        Identity->DisplayModel <= LastModel;
}

static BOOLEAN PhpIsIntelNehalem(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x1A, 0x1E, 0x1F, 0x25, 0x2C, 0x2E, 0x2F };

    return PhCpuIdentityIsIntel(Identity) && PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models));
}

static BOOLEAN PhpIsIntelRaplAtom(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x37, 0x4A, 0x5A, 0x4C };

    return PhCpuIdentityIsIntel(Identity) && PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models));
}

static BOOLEAN PhpIsAmdZen(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return Identity->DisplayFamily == 0x17 ||
        Identity->DisplayFamily == 0x18 ||
        Identity->DisplayFamily == 0x19 ||
        Identity->DisplayFamily == 0x1A;
}

static BOOLEAN PhpIsAmdPreZenPStateLayout(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return Identity->DisplayFamily == 0x10 ||
        Identity->DisplayFamily == 0x11 ||
        Identity->DisplayFamily == 0x15 ||
        Identity->DisplayFamily == 0x16;
}

/**
 * Reads the CPU identity of the current processor.
 *
 * \param Identity Receives the identity.
 * \return TRUE on x86/x64, FALSE on other architectures.
 */
BOOLEAN NTAPI PhGetCpuIdentity(
    _Out_ PPH_CPU_IDENTITY Identity
    )
{
#if defined(_M_IX86) || defined(_M_X64)
    PH_CPU_IDENTITY identity;
    INT cpuInfo[4];
    ULONG maximumLeaf;
    ULONG signature;
    ULONG family;
    ULONG model;

    __cpuid(cpuInfo, 0);
    maximumLeaf = (ULONG)cpuInfo[0];

    if (maximumLeaf < 1)
        return FALSE;

    RtlZeroMemory(&identity, sizeof(PH_CPU_IDENTITY));
    identity.Vendor[0] = (ULONG)cpuInfo[1];
    identity.Vendor[1] = (ULONG)cpuInfo[3];
    identity.Vendor[2] = (ULONG)cpuInfo[2];

    __cpuid(cpuInfo, 1);
    signature = (ULONG)cpuInfo[0];
    family = (signature >> 8) & 0xF;
    model = (signature >> 4) & 0xF;

    identity.DisplayFamily = (USHORT)family;
    if (family == 0xF)
        identity.DisplayFamily += (USHORT)((signature >> 20) & 0xFF);

    identity.DisplayModel = (UCHAR)model;
    if (family >= 0x6)
        identity.DisplayModel |= (UCHAR)(((signature >> 16) & 0xF) << 4);

    identity.Stepping = (UCHAR)(signature & 0xF);

    if (maximumLeaf >= 7)
    {
        __cpuidex(cpuInfo, 7, 0);
        identity.Hybrid = !!(cpuInfo[3] & (1 << 15));
    }

    *Identity = identity;

    return TRUE;
#else
    UNREFERENCED_PARAMETER(Identity);

    return FALSE;
#endif
}

/**
 * Determines whether the identity is a GenuineIntel processor.
 *
 * \param Identity The CPU identity.
 * \return TRUE for GenuineIntel.
 */
BOOLEAN NTAPI PhCpuIdentityIsIntel(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return PhpCpuIdentityIsVendor(Identity, "GenuineIntel");
}

/**
 * Determines whether the identity is an AuthenticAMD or HygonGenuine processor.
 *
 * \param Identity The CPU identity.
 * \return TRUE for AuthenticAMD or HygonGenuine.
 */
BOOLEAN NTAPI PhCpuIdentityIsAmd(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return PhpCpuIdentityIsVendor(Identity, "AuthenticAMD") || PhpCpuIdentityIsVendor(Identity, "HygonGenuine");
}

/**
 * Extracts the TDP-to-watts scale of D18F5xE8 (TDP limit 3): [9:0] above [15:10], watts in 16.16 fixed point.
 */
static ULONG PhpAmdTdpToWattsScale(
    _In_ ULONG TdpLimit3
    )
{
    return ((TdpLimit3 & 0x3FF) << 6) | ((TdpLimit3 >> 10) & 0x3F);
}

/**
 * Converts the processor TDP of a Family 15h or 16h node to watts.
 *
 * \param ProcessorTdp D18F4x1B8; [15:0] TDP.
 * \param TdpLimit3 D18F5xE8; the TDP-to-watts scale.
 * \param Watts Receives the TDP.
 * \return FALSE for a zero or implausible (256 W or more) TDP.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdProcessorTdpToWatts(
    _In_ ULONG ProcessorTdp,
    _In_ ULONG TdpLimit3,
    _Out_ PFLOAT Watts
    )
{
    ULONG64 fixed = (ULONG64)(ProcessorTdp & 0xFFFF) * PhpAmdTdpToWattsScale(TdpLimit3);

    if (fixed == 0 || (fixed >> 16) >= 256)
        return FALSE;

    *Watts = (FLOAT)fixed / 65536.0f;
    return TRUE;
}

/**
 * Converts the TDP running average of a Family 15h node to the processor power in watts:
 * ((TDP limit + base TDP) << range - capture) x TDP-to-watts / 2^(16 + range).
 *
 * \param RunningAverage D18F5xE0; [3:0] range - 1, the signed capture above it ([25:4], [31:4] from model 60h).
 * \param ProcessorTdp D18F4x1B8; [31:16] base TDP.
 * \param TdpLimit3 D18F5xE8; [28:16] TDP limit ([31:16] from model 60h) and the TDP-to-watts scale.
 * \param Identity The CPU identity.
 * \param Watts Receives the processor power.
 * \return FALSE outside Family 15h models 00h-0Fh and 60h-7Fh, for the range 0Eh that saturates the average
 * on models 00h-0Fh (a write the driver does not make fixes it), or for a negative result.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTdpRunningAverageToWatts(
    _In_ ULONG RunningAverage,
    _In_ ULONG ProcessorTdp,
    _In_ ULONG TdpLimit3,
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PFLOAT Watts
    )
{
    BOOLEAN excavator;
    ULONG range;
    LONG capture;
    ULONG limit;
    LONG64 power;

    if (!PhCpuIdentityIsAmd(Identity) || Identity->DisplayFamily != 0x15)
        return FALSE;

    if (PhpCpuIdentityIsModelRange(Identity, 0x15, 0x00, 0x0F))
        excavator = FALSE;
    else if (PhpCpuIdentityIsModelRange(Identity, 0x15, 0x60, 0x7F))
        excavator = TRUE;
    else
        return FALSE;

    if (!excavator && (RunningAverage & 0xF) == 0xE)
        return FALSE;

    range = (RunningAverage & 0xF) + 1;

    if (excavator)
    {
        capture = (LONG)RunningAverage >> 4; // [31:4], sign at bit 31
        limit = TdpLimit3 >> 16;
    }
    else
    {
        capture = (LONG)(((RunningAverage >> 4) & 0x3FFFFF) << 10) >> 10; // [25:4], sign at bit 25
        limit = (TdpLimit3 >> 16) & 0x1FFF;
    }

    power = (((LONG64)limit + (ProcessorTdp >> 16)) << range) - capture;
    power *= PhpAmdTdpToWattsScale(TdpLimit3);

    if (power < 0)
        return FALSE;

    *Watts = (FLOAT)((DOUBLE)power / (DOUBLE)(1ULL << (16 + range)));
    return TRUE;
}

/**
 * Converts the compute unit power accumulator delta of a Family 15h or 16h compute unit to watts.
 *
 * \param DeltaAccumulator The CU_PWR_ACCUMULATOR delta, wrapped at CU_MAX_PWR_ACCUMULATOR.
 * \param DeltaPtsc The PTSC delta over the same interval.
 * \param SampleTimeRatio CpuPwrSampleTimeRatio, CPUID 8000_0007h ECX.
 * \return DeltaAccumulator x SampleTimeRatio x 1000 / DeltaPtsc microwatts in watts, or 0 when DeltaPtsc is 0.
 */
FLOAT NTAPI PhAmdComputeUnitPowerToWatts(
    _In_ ULONG64 DeltaAccumulator,
    _In_ ULONG64 DeltaPtsc,
    _In_ ULONG SampleTimeRatio
    )
{
    if (DeltaPtsc == 0)
        return 0.0f;

    return (FLOAT)((DOUBLE)DeltaAccumulator * (DOUBLE)SampleTimeRatio * 1000.0 / (DOUBLE)DeltaPtsc / 1000000.0);
}

/**
 * Determines whether the identity is a CentaurHauls or Zhaoxin ("  Shanghai  ") processor.
 *
 * \param Identity The CPU identity.
 * \return TRUE for CentaurHauls or "  Shanghai  ".
 */
BOOLEAN NTAPI PhCpuIdentityIsCentaur(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return PhpCpuIdentityIsVendor(Identity, "CentaurHauls") || PhpCpuIdentityIsVendor(Identity, "  Shanghai  ");
}

/**
 * Returns the critical temperature MSR of a Centaur or Zhaoxin model.
 *
 * \param Identity The CPU identity.
 * \return The MSR, or 0 when the model has none.
 */
ULONG NTAPI PhCentaurCriticalTemperatureMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x3B, 0x5B };
    static const UCHAR altModels[] = { 0x6B, 0x7B };

    if (!PhCpuIdentityIsCentaur(Identity))
        return 0;

    if (PhpCpuIdentityIsModel(Identity, 0x07, models, RTL_NUMBER_OF(models)))
        return PH_CENTAUR_MSR_TEMPERATURE_CRIT;
    if (PhpCpuIdentityIsModel(Identity, 0x07, altModels, RTL_NUMBER_OF(altModels)))
        return PH_CENTAUR_MSR_TEMPERATURE_CRIT_ALT;

    return 0;
}

/**
 * Converts the Centaur and Zhaoxin temperature MSR (1423h) to degrees Celsius.
 *
 * \param Value The MSR value.
 * \param Celsius Receives bits 23:0.
 * \return FALSE for an implausible reading.
 */
_Success_(return)
BOOLEAN NTAPI PhCentaurTemperatureToCelsius(
    _In_ ULONG64 Value,
    _Out_ PFLOAT Celsius
    )
{
    ULONG celsius = (ULONG)(Value & 0xFFFFFF);

    if (celsius > 0xFF)
        return FALSE;

    *Celsius = (FLOAT)celsius;
    return TRUE;
}

/**
 * Retrieves the width of the IA32_THERM_STATUS or IA32_PACKAGE_THERM_STATUS digital readout.
 *
 * \param Identity The CPU identity.
 * \param Package TRUE for IA32_PACKAGE_THERM_STATUS.
 * \return 0x7F (bits 22:16) through Ice Lake, on the Atom cores before Gracemont and for the Sapphire
 * and Emerald Rapids core readout; 0xFF (bits 23:16) otherwise.
 */
ULONG NTAPI PhIntelThermReadoutMask(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ BOOLEAN Package
    )
{
    static const UCHAR models7[] =
    {
        0x0E, 0x0F, 0x16, 0x17, 0x1D, // Yonah, Core 2
        0x1A, 0x1E, 0x1F, 0x2E, 0x25, 0x2C, 0x2F, // Nehalem, Westmere
        0x2A, 0x2D, 0x3A, 0x3E, 0x3C, 0x3F, 0x45, 0x46, // Sandy Bridge, Ivy Bridge, Haswell
        0x3D, 0x47, 0x4F, 0x56, // Broadwell
        0x4E, 0x5E, 0x55, 0x8E, 0x9E, 0xA5, 0xA6, 0x66, // Skylake, Kaby/Coffee/Comet Lake, Cannon Lake
        0x7D, 0x7E, 0x9D, 0x6A, 0x6C, // Ice Lake
        0x27, 0x35, 0x36, // Saltwell
        0x37, 0x4D, 0x4A, 0x5A, 0x5D, 0x4C, 0x75, // Silvermont, Airmont
        0x5C, 0x5F, 0x7A, 0x86, 0x96, 0x9C, // Goldmont, Goldmont Plus, Tremont
        0x57, 0x85, // Xeon Phi
    };
    static const UCHAR modelsCore7[] = { 0x8F, 0xCF }; // Sapphire Rapids, Emerald Rapids

    if (!PhCpuIdentityIsIntel(Identity))
        return 0x7F;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models7, RTL_NUMBER_OF(models7)))
        return 0x7F;
    if (!Package && PhpCpuIdentityIsModel(Identity, 0x06, modelsCore7, RTL_NUMBER_OF(modelsCore7)))
        return 0x7F;

    return 0xFF;
}

/**
 * Converts IA32_THERM_STATUS to degrees Celsius.
 *
 * \param ThermStatus The MSR value.
 * \param TjMax The TjMax in degrees Celsius.
 * \param ReadoutMask The readout width from PhIntelThermReadoutMask.
 * \param Celsius Receives TjMax minus the digital readout (from bit 16).
 * \return FALSE when the reading-valid bit (31) is clear.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelThermStatusToCelsius(
    _In_ ULONG64 ThermStatus,
    _In_ ULONG TjMax,
    _In_ ULONG ReadoutMask,
    _Out_ PFLOAT Celsius
    )
{
    ULONG readout;

    if (!(ThermStatus & (1ULL << 31)))
        return FALSE;

    readout = (ULONG)(ThermStatus >> 16) & ReadoutMask;
    *Celsius = (FLOAT)TjMax - (FLOAT)readout;

    return TRUE;
}

/**
 * Converts IA32_PACKAGE_THERM_STATUS to degrees Celsius.
 *
 * \param PackageThermStatus The MSR value.
 * \param TjMax The TjMax in degrees Celsius.
 * \param ReadoutMask The readout width from PhIntelThermReadoutMask.
 * \return TjMax minus the digital readout (from bit 16).
 */
FLOAT NTAPI PhIntelPackageThermStatusToCelsius(
    _In_ ULONG64 PackageThermStatus,
    _In_ ULONG TjMax,
    _In_ ULONG ReadoutMask
    )
{
    ULONG readout;

    readout = (ULONG)(PackageThermStatus >> 16) & ReadoutMask;

    return (FLOAT)TjMax - (FLOAT)readout;
}

/**
 * Extracts TjMax from MSR_TEMPERATURE_TARGET.
 *
 * \param TemperatureTarget The MSR value.
 * \return TjMax (bits 23:16) in degrees Celsius, or 0 when unavailable or outside 50-150.
 */
ULONG NTAPI PhIntelTemperatureTargetTjMax(
    _In_ ULONG64 TemperatureTarget
    )
{
    ULONG tjMax;

    tjMax = (ULONG)(TemperatureTarget >> 16) & 0xFF;

    if (tjMax < 50 || tjMax > 150)
        return 0;

    return tjMax;
}

/**
 * Retrieves the fixed TjMax of an Atom whose MSR_TEMPERATURE_TARGET is absent or zero.
 *
 * \param Identity The CPU identity.
 * \return TjMax in degrees Celsius, or 0 when the model has no fixed value.
 */
ULONG NTAPI PhIntelFixedTjMax(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models90[] = { 0x27, 0x35, 0x37, 0x4A, 0x5A, 0x4C }; // Saltwell, Silvermont, Airmont
    static const UCHAR models100[] = { 0x36 }; // Cedarview
    static const UCHAR models105[] = { 0x5C, 0x5F, 0x7A, 0x86, 0x96, 0x9C }; // Goldmont, Goldmont Plus, Tremont

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;

    // Bay Trail E38xx (Silvermont stepping 9) is the 110 C part.
    if (Identity->DisplayFamily == 0x06 && Identity->DisplayModel == 0x37 && Identity->Stepping == 9)
        return 110;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models90, RTL_NUMBER_OF(models90)))
        return 90;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models100, RTL_NUMBER_OF(models100)))
        return 100;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models105, RTL_NUMBER_OF(models105)))
        return 105;

    return 0;
}

/**
 * Selects the core performance limit reasons MSR of a processor.
 *
 * \param Identity The processor identity.
 * \return MSR_CORE_PERF_LIMIT_REASONS (690h on Haswell, Broadwell and Xeon Phi, 64Fh on Skylake and later), or 0.
 */
ULONG NTAPI PhIntelLimitReasonsMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    // Haswell, Broadwell, their servers, Xeon Phi
    static const UCHAR models690[] = { 0x3C, 0x3D, 0x45, 0x46, 0x47, 0x3F, 0x4F, 0x56, 0x57, 0x85 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models690, RTL_NUMBER_OF(models690)))
        return PH_INTEL_MSR_HSW_CORE_PERF_LIMIT_REASONS;

    return PH_INTEL_MSR_CORE_PERF_LIMIT_REASONS;
}

/**
 * Determines whether the limit reasons of a processor are read from the log
 * half of its limit reasons MSR, bits 31:16.
 *
 * \param Identity The processor identity.
 * \return TRUE on Intel processors other than the Skylake, Ice Lake, Sapphire
 * Rapids and Emerald Rapids servers, whose status half is read; FALSE
 * otherwise.
 */
BOOLEAN NTAPI PhIntelLimitReasonsLogged(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR modelsStatus[] = { 0x55, 0x6A, 0x6C, 0x8F, 0xCF };

    if (!PhCpuIdentityIsIntel(Identity))
        return FALSE;
    if (PhpCpuIdentityIsModel(Identity, 0x06, modelsStatus, RTL_NUMBER_OF(modelsStatus)))
        return FALSE;

    return TRUE;
}

/**
 * Retrieves the MSR whose BCLK strap scales the RAPL power readings.
 *
 * \param Identity The processor identity.
 * \return 61Eh on Haswell, Broadwell, the Skylake and Ice Lake servers and Ice Lake to Rocket Lake
 * clients (not Rocket Lake stepping 0), otherwise 0.
 */
ULONG NTAPI PhIntelBclkStrapMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] =
    {
        0x3C, 0x46, 0x45, 0x3F, 0x3D, 0x47, 0x4F, 0x56, 0x55, 0x6A, 0x6C,
        0x7D, 0x7E, 0x9D, 0x8C, 0x8D, 0xA7, 0xD7,
    };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (Identity->DisplayFamily == 0x06 && Identity->DisplayModel == 0xA7 && Identity->Stepping == 0)
        return 0;
    if (PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)))
        return PH_INTEL_MSR_BCLK_STRAP;

    return 0;
}

/**
 * Converts the BCLK strap to the factor of the package, core, graphics and platform power.
 *
 * \param BclkStrap The MSR value.
 * \return 0.8, 0.6 or 0.4 for bits 1:0 = 1, 2, 3; otherwise 1.
 */
FLOAT NTAPI PhIntelBclkStrapPowerScale(
    _In_ ULONG64 BclkStrap
    )
{
    switch (BclkStrap & 0x3)
    {
    case 1:
        return 0.8f;
    case 2:
        return 0.6f;
    case 3:
        return 0.4f;
    default:
        return 1.0f;
    }
}

/**
 * Retrieves the MSR that counts core C6 residency.
 *
 * \param Identity The processor identity.
 * \return 3FFh on Xeon Phi, otherwise 3FDh.
 */
ULONG NTAPI PhIntelCoreC6ResidencyMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR phiModels[] = { 0x57, 0x85 };

    if (PhCpuIdentityIsIntel(Identity) && PhpCpuIdentityIsModel(Identity, 0x06, phiModels, RTL_NUMBER_OF(phiModels)))
        return 0x3FF;

    return 0x3FD;
}

/**
 * Determines whether MSR_VR_CURRENT_CONFIG holds PL4 in RAPL power units. Earlier parts and
 * models outside the list hold a VR current limit in the same field.
 *
 * \param Identity The processor identity.
 * \return TRUE when [12:0] is PL4.
 */
BOOLEAN NTAPI PhIntelHasPl4(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    // ICL-L, TGL-L, ADL, ADL-N, RPL, MTL, ARL-H, ARL-U, PTL, WCL; not ARL-S, LNL, RPL-S, BTL.
    static const UCHAR models6[] = { 0x7E, 0x8C, 0x97, 0x9A, 0xBE, 0xB7, 0xBA, 0xAC, 0xAA, 0xC5, 0xB5, 0xCC, 0xD5 };
    static const UCHAR models18[] = { 0x01, 0x03 }; // Nova Lake

    if (!PhCpuIdentityIsIntel(Identity))
        return FALSE;

    return PhpCpuIdentityIsModel(Identity, 0x06, models6, RTL_NUMBER_OF(models6)) ||
        PhpCpuIdentityIsModel(Identity, 0x12, models18, RTL_NUMBER_OF(models18));
}

/**
 * Extracts the current uncore ratio from MSR_UNCORE_PERF_STATUS.
 *
 * \param UncorePerfStatus The MSR value.
 * \return The ratio (bits 6:0), in units of the bus clock.
 */
ULONG NTAPI PhIntelUncoreRatio(
    _In_ ULONG64 UncorePerfStatus
    )
{
    return (ULONG)UncorePerfStatus & 0x7F;
}

/**
 * Extracts the uncore voltage from MSR_UNCORE_PERF_STATUS.
 *
 * \param UncorePerfStatus The MSR value.
 * \param Identity The processor identity.
 * \return The voltage (bits 63:48, in units of 1/8192 V), or 0 on a model without the field.
 */
FLOAT NTAPI PhIntelUncoreVolts(
    _In_ ULONG64 UncorePerfStatus,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    // Ice Lake and later, client and server; Nova Lake and Diamond Rapids.
    static const UCHAR models6[] =
    {
        0x7D, 0x7E, 0x6A, 0x6C, 0x9D, 0xA7, 0xA8, 0x8C, 0x8D, 0x97, 0x9A, 0xBE, 0x8F, 0x95, 0xB7, 0xBF,
        0xBA, 0xD7, 0xCF, 0xAA, 0xAC, 0xAD, 0xAE, 0xB5, 0xC5, 0xC6, 0xCA, 0xBC, 0xBD, 0xCC, 0xE5, 0xD5,
    };
    static const UCHAR models18[] = { 0x01, 0x03, 0x06, 0x07, 0x09, 0x0A };
    static const UCHAR models19[] = { 0x01, 0x08 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0.0f;

    if (!PhpCpuIdentityIsModel(Identity, 0x06, models6, RTL_NUMBER_OF(models6)) &&
        !PhpCpuIdentityIsModel(Identity, 0x12, models18, RTL_NUMBER_OF(models18)) &&
        !PhpCpuIdentityIsModel(Identity, 0x13, models19, RTL_NUMBER_OF(models19)))
    {
        return 0.0f;
    }

    return (FLOAT)(USHORT)(UncorePerfStatus >> 48) / 8192.0f;
}

/**
 * Decodes the energy status unit from MSR_RAPL_POWER_UNIT (Intel) or RAPL_PWR_UNIT (AMD).
 *
 * \param RaplPowerUnit The MSR value.
 * \param Identity The CPU identity.
 * \return Joules per energy counter increment.
 */
FLOAT NTAPI PhRaplEnergyUnitJoules(
    _In_ ULONG64 RaplPowerUnit,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    ULONG energyUnit;

    energyUnit = (ULONG)(RaplPowerUnit >> 8) & 0x1F;

    if (PhpIsIntelRaplAtom(Identity))
        return (FLOAT)(1UL << energyUnit) * 0.000001f;

    return 1.0f / (FLOAT)(1UL << energyUnit);
}

/**
 * Decodes the power unit from MSR_RAPL_POWER_UNIT (Intel) or RAPL_PWR_UNIT (AMD).
 *
 * \param RaplPowerUnit The MSR value.
 * \param Identity The CPU identity.
 * \return Watts per power field increment.
 */
FLOAT NTAPI PhRaplPowerUnitWatts(
    _In_ ULONG64 RaplPowerUnit,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    ULONG powerUnit;

    powerUnit = (ULONG)RaplPowerUnit & 0xF;

    if (PhpIsIntelRaplAtom(Identity))
        return (FLOAT)(1UL << powerUnit) * 0.001f;

    return 1.0f / (FLOAT)(1UL << powerUnit);
}

/**
 * Decodes the energy unit for MSR_DRAM_ENERGY_STATUS.
 *
 * \param RaplPowerUnit The MSR_RAPL_POWER_UNIT value.
 * \param Identity The CPU identity.
 * \return Joules per DRAM energy counter increment.
 */
FLOAT NTAPI PhIntelRaplDramEnergyUnitJoules(
    _In_ ULONG64 RaplPowerUnit,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x3F, 0x4F, 0x56, 0x55, 0x6A, 0x6C, 0x57, 0x85 };

    if (PhCpuIdentityIsIntel(Identity) && PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)))
        return 0.0000153f;

    return PhRaplEnergyUnitJoules(RaplPowerUnit, Identity);
}

/**
 * Decodes the energy unit for MSR_PLATFORM_ENERGY_STATUS (PSYS).
 *
 * \param RaplPowerUnit The MSR_RAPL_POWER_UNIT value.
 * \param Identity The CPU identity.
 * \return Joules per platform energy counter increment.
 */
FLOAT NTAPI PhIntelRaplPlatformEnergyUnitJoules(
    _In_ ULONG64 RaplPowerUnit,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x8F, 0xCF };

    if (PhCpuIdentityIsIntel(Identity) && PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)))
        return 1.0f;

    return PhRaplEnergyUnitJoules(RaplPowerUnit, Identity);
}

/**
 * Extracts the current core ratio from IA32_PERF_STATUS.
 *
 * \param PerfStatus The MSR value.
 * \param Identity The CPU identity.
 * \return The ratio (multiply by the bus clock for MHz), or 0 for a non-Intel identity.
 */
ULONG NTAPI PhIntelPerfStatusRatio(
    _In_ ULONG64 PerfStatus,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    if (!PhCpuIdentityIsIntel(Identity))
        return 0;

    if (PhpIsIntelNehalem(Identity))
        return (ULONG)PerfStatus & 0xFF;

    return (ULONG)(PerfStatus >> 8) & 0xFF;
}

/**
 * Extracts the core voltage from IA32_PERF_STATUS.
 *
 * \param PerfStatus The MSR value.
 * \param Identity The CPU identity.
 * \return Bits 47:32 in 1/8192 V, or 0 where the field is not documented.
 */
FLOAT NTAPI PhIntelPerfStatusToVolts(
    _In_ ULONG64 PerfStatus,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR atomModels[] = { 0x36, 0x37, 0x4D, 0x4A, 0x5A, 0x4C, 0x75 };
    static const UCHAR phiModels[] = { 0x57, 0x85 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0.0f;
    if (PhpIsIntelNehalem(Identity))
        return 0.0f;
    if (PhpCpuIdentityIsModel(Identity, 0x06, atomModels, RTL_NUMBER_OF(atomModels)))
        return 0.0f;
    if (PhpCpuIdentityIsModel(Identity, 0x06, phiModels, RTL_NUMBER_OF(phiModels)))
        return 0.0f;

    return (FLOAT)((ULONG)(PerfStatus >> 32) & 0xFFFF) / 8192.0f;
}

/**
 * Retrieves the MSR that holds the core ratio and voltage in place of IA32_PERF_STATUS.
 *
 * \param Identity The CPU identity.
 * \return 196h on Intel families 12h and later, otherwise 0.
 */
ULONG NTAPI PhIntelCorePerfStatusMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    if (PhCpuIdentityIsIntel(Identity) && Identity->DisplayFamily >= 0x12)
        return PH_INTEL_MSR_CORE_PERF_STATUS;

    return 0;
}

/**
 * Decodes the core ratio and voltage from MSR 196h.
 *
 * \param CorePerfStatus The MSR value.
 * \param Ratio Receives bits 15:0 in sixths; 0 when the field is 0.
 * \param Volts Receives bits 31:16 in 2.5 mV; 0 when the field is 0.
 * \return FALSE when bits 31:0 are 0: IA32_PERF_STATUS stands in.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelCorePerfStatusDecode(
    _In_ ULONG64 CorePerfStatus,
    _Out_ PFLOAT Ratio,
    _Out_ PFLOAT Volts
    )
{
    if (!(CorePerfStatus & 0xFFFFFFFF))
        return FALSE;

    *Ratio = (FLOAT)((ULONG)CorePerfStatus & 0xFFFF) / 6.0f;
    *Volts = (FLOAT)((ULONG)(CorePerfStatus >> 16) & 0xFFFF) * 0.0025f;
    return TRUE;
}

/**
 * Retrieves the MSR that holds a turbo ratio limit a byte for groups of active cores.
 *
 * \param Identity The CPU identity.
 * \return MSR_TURBO_RATIO_LIMIT, or 0 on Xeon Phi, which packs it differently.
 */
ULONG NTAPI PhIntelTurboRatioLimitMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR phiModels[] = { 0x57, 0x85 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (PhpCpuIdentityIsModel(Identity, 0x06, phiModels, RTL_NUMBER_OF(phiModels)))
        return 0;

    return PH_INTEL_MSR_TURBO_RATIO_LIMIT;
}

/**
 * Retrieves the MSR that holds the active core count of each MSR_TURBO_RATIO_LIMIT group.
 *
 * \param Identity The CPU identity.
 * \return MSR_TURBO_RATIO_LIMIT_CORES from Skylake-SP on, or 0 where the groups are 1 to 8 cores.
 */
ULONG NTAPI PhIntelTurboRatioCoresMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x55, 0x6A, 0x6C, 0x8F, 0xCF, 0xAD, 0xAE };
    static const UCHAR family13Models[] = { 0x01, 0x08 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (!PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)) &&
        !PhpCpuIdentityIsModel(Identity, 0x13, family13Models, RTL_NUMBER_OF(family13Models)))
        return 0;

    return PH_INTEL_MSR_TURBO_RATIO_LIMIT_CORES;
}

/**
 * Retrieves the MSR that selects the bus clock, which MSR_PLATFORM_INFO multiplies.
 *
 * \param Identity The CPU identity.
 * \return MSR_FSB_FREQ on Silvermont and Airmont, or 0 where the bus clock is fixed.
 */
ULONG NTAPI PhIntelFsbFreqMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x37, 0x4D, 0x4A, 0x5A, 0x4C, 0x75 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (!PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)))
        return 0;

    return PH_INTEL_MSR_FSB_FREQ;
}

/**
 * Decodes the bus clock of a Silvermont or Airmont processor.
 *
 * \param FsbFreq MSR_FSB_FREQ.
 * \param Identity The CPU identity.
 * \return The bus clock in MHz, or 0 when the model or the selection is not known.
 */
FLOAT NTAPI PhIntelFsbFreqToMhz(
    _In_ ULONG64 FsbFreq,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    // 100 MHz x 5/6, 1, 4/3, 7/6, 4/5; Cherry Trail adds 14/15, 9/10, 8/9, 7/8.
    static const FLOAT clocks[] = { 83.3333f, 100.0f, 133.3333f, 116.6667f, 80.0f, 93.3333f, 90.0f, 88.8889f, 87.5f };
    static const UCHAR silvermont[] = { 0x37, 0x4D };
    static const UCHAR cherryTrail[] = { 0x4C };
    ULONG select;
    ULONG count;

    if (PhpCpuIdentityIsModel(Identity, 0x06, silvermont, RTL_NUMBER_OF(silvermont)))
    {
        select = (ULONG)FsbFreq & 0x7;
        count = 5;
    }
    else if (PhpCpuIdentityIsModel(Identity, 0x06, cherryTrail, RTL_NUMBER_OF(cherryTrail)))
    {
        select = (ULONG)FsbFreq & 0xF;
        count = RTL_NUMBER_OF(clocks);
    }
    else
    {
        return 0.0f;
    }

    return select < count ? clocks[select] : 0.0f;
}

/**
 * Retrieves the MSR whose bit 31 sets the step of the core VID in IA32_PERF_STATUS.
 *
 * \param Identity The CPU identity.
 * \return 66Bh on Silvermont and Airmont, or 0 elsewhere.
 */
ULONG NTAPI PhIntelVidStepMsr(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0x37, 0x4D, 0x4A, 0x5A, 0x4C, 0x75 };

    if (!PhCpuIdentityIsIntel(Identity))
        return 0;
    if (!PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)))
        return 0;

    return 0x66B;
}

/**
 * Decodes the Silvermont and Airmont core voltage.
 *
 * \param PerfStatus IA32_PERF_STATUS.
 * \param VidStep The MSR PhIntelVidStepMsr names.
 * \return Bits 6:0 of PerfStatus in 5 mV steps when bit 31 of VidStep is set, else in 10 mV steps.
 */
FLOAT NTAPI PhIntelVidToVolts(
    _In_ ULONG64 PerfStatus,
    _In_ ULONG64 VidStep
    )
{
    FLOAT step = (VidStep & 0x80000000) ? 0.005f : 0.01f;

    return (FLOAT)((ULONG)PerfStatus & 0x7F) * step;
}

/**
 * Determines whether the PCU mailbox's PCH energy counter counts in 64ths of
 * the energy unit.
 *
 * \param Identity The CPU identity.
 * \return TRUE on family 6 models CCh, E5h and D5h and on family 12h.
 */
BOOLEAN NTAPI PhIntelPchEnergyDivided(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR models[] = { 0xCC, 0xE5, 0xD5 };

    if (!PhCpuIdentityIsIntel(Identity))
        return FALSE;

    return PhpCpuIdentityIsModel(Identity, 0x06, models, RTL_NUMBER_OF(models)) || Identity->DisplayFamily == 0x12;
}

/**
 * Decodes the on-demand clock modulation duty cycle.
 *
 * \param ClockModulation IA32_CLOCK_MODULATION.
 * \param ThermalPower CPUID 6 EAX; bit 5 is the extended duty cycle.
 * \return The duty cycle in percent: 100 when bit 4 is clear; with the
 * extended duty cycle bits 3:0 x 6.25, or 50 when they are 0; else bits 3:1 x
 * 12.5.
 */
FLOAT NTAPI PhIntelClockModulationDuty(
    _In_ ULONG64 ClockModulation,
    _In_ ULONG ThermalPower
    )
{
    FLOAT duty;

    if (!(ClockModulation & 0x10))
        return 100.0f;

    if (!(ThermalPower & 0x20))
        return (FLOAT)((ClockModulation >> 1) & 0x7) * 12.5f;

    duty = (FLOAT)(ClockModulation & 0xF) * 6.25f;

    if (duty == 0.0f)
        return 50.0f;

    return duty;
}

/**
 * Converts SMN THM_TCON_CUR_TMP to Tctl in degrees Celsius.
 *
 * \param ThmTconCurTmp The register value.
 * \param Celsius Receives CUR_TEMP (bits 31:21) x 0.125, minus 49 when
 * CUR_TEMP_RANGE_SEL (bit 19) is set or CUR_TEMP_TJ_SEL (bits 17:16) is 0b11.
 * \return FALSE when the read returned the PCI error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTctlToCelsius(
    _In_ ULONG ThmTconCurTmp,
    _Out_ PFLOAT Celsius
    )
{
    FLOAT celsius;

    if (ThmTconCurTmp == ULONG_MAX)
        return FALSE;

    celsius = (FLOAT)(ThmTconCurTmp >> 21) * 0.125f;

    if ((ThmTconCurTmp & (1UL << 19)) || ((ThmTconCurTmp >> 16) & 0x3) == 0x3)
        celsius -= 49.0f;

    *Celsius = celsius;

    return TRUE;
}

/**
 * Returns the Tctl to Tdie offset for Family 17h SKUs that report an offset Tctl.
 *
 * \param Identity The CPU identity.
 * \param BrandString The processor brand string.
 * \return Degrees Celsius to subtract from Tctl to obtain Tdie, or 0 when Tctl equals Tdie.
 */
FLOAT NTAPI PhAmdTctlOffset(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ PCPH_STRINGREF BrandString
    )
{
    static const struct
    {
        PCWSTR Name;
        FLOAT Offset;
    } offsets[] =
    {
        { L"Ryzen 5 1600X", 20.0f },
        { L"Ryzen 7 1700X", 20.0f },
        { L"Ryzen 7 1800X", 20.0f },
        { L"Ryzen 7 2700X", 10.0f },
        { L"Ryzen Threadripper 19", 27.0f },
        { L"Ryzen Threadripper 29", 27.0f },
    };

    if (!PhpCpuIdentityIsVendor(Identity, "AuthenticAMD") || Identity->DisplayFamily != 0x17)
        return 0.0f;

    for (ULONG i = 0; i < RTL_NUMBER_OF(offsets); i++)
    {
        if (PhFindStringInStringRefZ(BrandString, offsets[i].Name, FALSE) != SIZE_MAX)
            return offsets[i].Offset;
    }

    return 0.0f;
}

/**
 * Converts an SMN per-CCD temperature register to degrees Celsius.
 *
 * \param Tccd The register value.
 * \param Celsius Receives bits 10:0 x 0.125 minus 49.
 * \return FALSE when the valid bit (11) is clear or the read returned the PCI error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTccdToCelsius(
    _In_ ULONG Tccd,
    _Out_ PFLOAT Celsius
    )
{
    if (Tccd == ULONG_MAX || !(Tccd & (1UL << 11)))
        return FALSE;

    *Celsius = (FLOAT)(Tccd & 0x7FF) * 0.125f - 49.0f;

    return TRUE;
}

/**
 * Locates the SMN per-CCD temperature registers.
 *
 * \param Identity The CPU identity.
 * \param BaseAddress Receives the SMN address of CCD 0; CCD i is at BaseAddress + 4 * i.
 * \param MaximumCount Receives the number of CCD registers to probe.
 * \return FALSE when the model has no known per-CCD temperature registers.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTccdAddressRange(
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PULONG BaseAddress,
    _Out_ PULONG MaximumCount
    )
{
    static const UCHAR zen1Models[] = { 0x01, 0x08, 0x11, 0x18 };
    static const UCHAR zen2Models[] = { 0x31, 0x47, 0x60, 0x68, 0x71 };
    static const UCHAR zen3Models[] = { 0x00, 0x01, 0x08, 0x21 };
    ULONG offset;
    ULONG count;

    if (!PhCpuIdentityIsAmd(Identity))
        return FALSE;

    if (
        PhpCpuIdentityIsModel(Identity, 0x17, zen1Models, RTL_NUMBER_OF(zen1Models)) ||
        PhpCpuIdentityIsModel(Identity, 0x18, zen1Models, RTL_NUMBER_OF(zen1Models))
        )
    {
        offset = 0x154;
        count = 4;
    }
    else if (PhpCpuIdentityIsModel(Identity, 0x17, zen2Models, RTL_NUMBER_OF(zen2Models)))
    {
        offset = 0x154;
        count = 8;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x17, 0xA0, 0xAF))
    {
        offset = 0x300;
        count = 8;
    }
    else if (
        PhpCpuIdentityIsModel(Identity, 0x19, zen3Models, RTL_NUMBER_OF(zen3Models)) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x50, 0x5F)
        )
    {
        offset = 0x154;
        count = 8;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x19, 0x40, 0x4F))
    {
        offset = 0x300;
        count = 8;
    }
    else if (
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0xA0, 0xAF)
        )
    {
        offset = 0x300;
        count = 12;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x19, 0x60, 0x7F))
    {
        offset = 0x308;
        count = 8;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x00, 0x1F))
    {
        offset = 0x1F0;
        count = 16;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x40, 0x4F))
    {
        offset = 0x308;
        count = 8;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x70, 0x7F))
    {
        offset = 0x78;
        count = 2;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x80, 0x8F))
    {
        offset = 0x84;
        count = 8;
    }
    else if (
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x50, 0x5F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x90, 0xAF) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0xC0, 0xCF)
        )
    {
        offset = 0x154;
        count = 8;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0xE0, 0xEF))
    {
        offset = 0x70;
        count = 8;
    }
    else
    {
        return FALSE;
    }

    *BaseAddress = PH_AMD_SMN_THM_TCON_CUR_TMP + offset;
    *MaximumCount = count;

    return TRUE;
}

/**
 * Converts an SMN thermal diode register to degrees Celsius.
 *
 * \param Value The register value.
 * \param Format The layout from PhAmdTmonAddressRange: 0 for the valid bit 11
 * and bits 23:12, 1 for the valid bit 10 and bits 22:11.
 * \param Celsius Receives the value field x 0.125 minus 49.
 * \return FALSE when the valid bit is clear or the read returned the PCI
 * error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTmonToCelsius(
    _In_ ULONG Value,
    _In_ ULONG Format,
    _Out_ PFLOAT Celsius
    )
{
    ULONG validBit;

    if (Format == 0)
        validBit = 11;
    else
        validBit = 10;

    if (Value == ULONG_MAX || !(Value & (1UL << validBit)))
        return FALSE;

    *Celsius = (FLOAT)((Value >> (validBit + 1)) & 0xFFF) * 0.125f - 49.0f;

    return TRUE;
}

/**
 * Locates the SMN thermal diode arrays.
 *
 * \param Identity The CPU identity.
 * \param LeftMaskAddress Receives the SMN address of the left presence mask.
 * \param RightMaskAddress Receives the SMN address of the right presence mask.
 * \param LeftBaseAddress Receives the SMN address of left reading 0; reading n
 * is at LeftBaseAddress + 4 * n, for each bit n set in the left mask.
 * \param RightBaseAddress Receives the SMN address of right reading 0, the
 * same way.
 * \param Format Receives the layout to pass to PhAmdTmonToCelsius.
 * \return FALSE when the model has no known thermal diode arrays.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdTmonAddressRange(
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PULONG LeftMaskAddress,
    _Out_ PULONG RightMaskAddress,
    _Out_ PULONG LeftBaseAddress,
    _Out_ PULONG RightBaseAddress,
    _Out_ PULONG Format
    )
{
    ULONG leftMask;
    ULONG rightMask;
    ULONG leftBase;
    ULONG rightBase;
    ULONG format;

    if (!PhCpuIdentityIsAmd(Identity))
        return FALSE;

    if (PhpCpuIdentityIsModelRange(Identity, 0x19, 0x70, 0x7F))
    {
        leftMask = 0x599DC;
        rightMask = 0x599F0;
        leftBase = 0x59834;
        rightBase = 0x598C4;
        format = 1;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x00, 0x1F))
    {
        leftMask = 0x598AC;
        rightMask = 0x5993C;
        leftBase = 0x59824;
        rightBase = 0x598B4;
        format = 0;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x20, 0x3F))
    {
        leftMask = 0x599A0;
        rightMask = 0x59ABC;
        leftBase = 0x59888;
        rightBase = 0x599A4;
        format = 1;
    }
    else if (
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x50, 0x5F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x90, 0xAF) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0xC0, 0xCF)
        )
    {
        leftMask = 0x598BC;
        rightMask = 0x5994C;
        leftBase = 0x59834;
        rightBase = 0x598C4;
        format = 0;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x70, 0x7F))
    {
        leftMask = 0x599BC;
        rightMask = 0x59AD8;
        leftBase = 0x598A4;
        rightBase = 0x599C0;
        format = 1;
    }
    else if (PhpCpuIdentityIsModelRange(Identity, 0x1A, 0xE0, 0xEF))
    {
        leftMask = 0x59A2C;
        rightMask = 0x59B4C;
        leftBase = 0x59914;
        rightBase = 0x59A30;
        format = 1;
    }
    else
    {
        return FALSE;
    }

    *LeftMaskAddress = leftMask;
    *RightMaskAddress = rightMask;
    *LeftBaseAddress = leftBase;
    *RightBaseAddress = rightBase;
    *Format = format;

    return TRUE;
}

/**
 * Converts pre-Zen ReportedTempCtrl (D18F3xA4 or D0F0xBC_xD8200CA4) to degrees Celsius.
 *
 * \param ReportedTempCtrl The register value.
 * \param Identity The CPU identity.
 * \param Celsius Receives CurTmp (bits 31:21) x 0.125; on Family 15h/16h minus 49
 * when CurTmpTjSel (bits 17:16) is 0b11.
 * \return FALSE for an unsupported family or the PCI error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdReportedTempCtrlToCelsius(
    _In_ ULONG ReportedTempCtrl,
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PFLOAT Celsius
    )
{
    ULONG curTmp;
    FLOAT celsius;

    if (!PhpCpuIdentityIsVendor(Identity, "AuthenticAMD"))
        return FALSE;
    if (ReportedTempCtrl == ULONG_MAX)
        return FALSE;

    switch (Identity->DisplayFamily)
    {
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x14:
    case 0x15:
    case 0x16:
        break;
    default:
        return FALSE;
    }

    curTmp = ReportedTempCtrl >> 21;

    if (PhpCpuIdentityIsModelRange(Identity, 0x15, 0x00, 0x0F))
        curTmp &= 0x7FC;

    celsius = (FLOAT)curTmp * 0.125f;

    if ((Identity->DisplayFamily == 0x15 || Identity->DisplayFamily == 0x16) && ((ReportedTempCtrl >> 16) & 0x3) == 0x3)
        celsius -= 49.0f;

    *Celsius = celsius;

    return TRUE;
}

/**
 * Decodes the core frequency from a P-state FID/DID field pair.
 *
 * \param PState PStateDef, HwPstateStatus (Zen) or COFVID_STATUS (pre-Zen).
 * \param Identity The CPU identity.
 * \param ClockPowerTimingControl0 D18F3xD4 (Family 14h: MainPllOpFreqId [5:0]); 0 when unavailable.
 * \param Status TRUE for HwPstateStatus or COFVID_STATUS, FALSE for PStateDef.
 * \return The core frequency in MHz, or 0 when undecodable.
 */
static FLOAT PhpAmdCoreCofMhz(
    _In_ ULONG64 PState,
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ ULONG ClockPowerTimingControl0,
    _In_ BOOLEAN Status
    )
{
    static CONST FLOAT family12hDivisors[] = { 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f };
    ULONG fid;
    ULONG did;

    if (!PhCpuIdentityIsAmd(Identity))
        return 0.0f;

    switch (Identity->DisplayFamily)
    {
    case 0x17:
    case 0x18:
    case 0x19:
        fid = (ULONG)PState & 0xFF;
        did = (ULONG)(PState >> 8) & 0x3F;

        // PStateDef has IddValue in bits 29:22; only the status carries FID bit 8 in bit 26.
        if (Status &&
            (PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
            PhpCpuIdentityIsModelRange(Identity, 0x19, 0x60, 0x7F) ||
            PhpCpuIdentityIsModelRange(Identity, 0x19, 0xA0, 0xAF)))
        {
            fid |= (ULONG)((PState >> 26) & 0x1) << 8;
        }

        if (did == 0)
            return 0.0f;

        return (FLOAT)fid * 200.0f / (FLOAT)did;
    case 0x1A:
        fid = (ULONG)PState & 0xFFF;
        did = (ULONG)(PState >> 38) & 0xF;

        if (fid <= 0x0F)
            return 0.0f;

        // PStateDef has VID bit 8 in bit 32; only the status carries the divisors.
        if (Status && did != 0)
        {
            // Bits 37:32 weigh the next divisor up out of 64.
            FLOAT weight = (FLOAT)((PState >> 32) & 0x3F) / 64.0f;

            return (FLOAT)fid * 5.0f * ((1.0f - weight) / (FLOAT)did + weight / (FLOAT)(did + 1));
        }

        return (FLOAT)fid * 5.0f;
    case 0x10:
    case 0x15:
    case 0x16:
        fid = (ULONG)PState & 0x3F;
        did = (ULONG)(PState >> 6) & 0x7;

        return 100.0f * (FLOAT)(fid + 0x10) / (FLOAT)(1UL << did);
    case 0x11:
        // CpuFid + 08h, where the other families add 10h.
        fid = (ULONG)PState & 0x3F;
        did = (ULONG)(PState >> 6) & 0x7;

        return 100.0f * (FLOAT)(fid + 0x08) / (FLOAT)(1UL << did);
    case 0x12:
        // CpuFid [8:4], CpuDid [3:0] indexes the divisor table.
        fid = (ULONG)(PState >> 4) & 0x1F;
        did = (ULONG)PState & 0xF;

        if (did >= RTL_NUMBER_OF(family12hDivisors))
            return 0.0f;

        return 100.0f * (FLOAT)(fid + 0x10) / family12hDivisors[did];
    case 0x14:
        {
            // The main PLL runs at (MainPllOpFreqId + 10h) x 100 MHz; CpuDidMSD [8:4] + CpuDidLSD [3:0] / 4 + 1 divides it.
            ULONG msd = (ULONG)(PState >> 4) & 0x1F;
            ULONG lsd = (ULONG)PState & 0xF;

            if (!ClockPowerTimingControl0)
                return 0.0f;

            return 100.0f * (FLOAT)((ClockPowerTimingControl0 & 0x3F) + 0x10) / ((FLOAT)msd + (FLOAT)lsd * 0.25f + 1.0f);
        }
    default:
        return 0.0f;
    }
}

/**
 * Decodes the core frequency of a PStateDef MSR.
 *
 * \param PStateDef The MSR value.
 * \param Identity The CPU identity.
 * \param ClockPowerTimingControl0 D18F3xD4, needed by Family 14h; 0 when unavailable.
 * \return The core frequency in MHz, or 0 when PstateEn (bit 63) is clear or undecodable.
 */
FLOAT NTAPI PhAmdPStateDefToMhz(
    _In_ ULONG64 PStateDef,
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ ULONG ClockPowerTimingControl0
    )
{
    if (!(PStateDef & (1ULL << 63)))
        return 0.0f;

    return PhpAmdCoreCofMhz(PStateDef, Identity, ClockPowerTimingControl0, FALSE);
}

/**
 * Decodes the number of boosted P-states of a pre-Zen processor. They come first in the PStateDef MSRs, so P0 is
 * PStateDef[count].
 *
 * \param CpbControl D18F4x15C.
 * \param Identity The CPU identity.
 * \return The number of boosted P-states.
 */
ULONG NTAPI PhAmdBoostStateCount(
    _In_ ULONG CpbControl,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    if (Identity->DisplayFamily == 0x10)
        return (CpbControl >> 2) & 0x1;

    return (CpbControl >> 2) & 0x7;
}

/**
 * Decodes the current core frequency of HwPstateStatus (Zen) or COFVID_STATUS (pre-Zen).
 *
 * \param HwPStateStatus The MSR value.
 * \param Identity The CPU identity.
 * \param ClockPowerTimingControl0 D18F3xD4, needed by Family 14h; 0 when unavailable.
 * \return The core frequency in MHz, or 0 when undecodable.
 */
FLOAT NTAPI PhAmdHwPStateStatusToMhz(
    _In_ ULONG64 HwPStateStatus,
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ ULONG ClockPowerTimingControl0
    )
{
    return PhpAmdCoreCofMhz(HwPStateStatus, Identity, ClockPowerTimingControl0, TRUE);
}

/**
 * Extracts CpuVid from PStateDef, HwPstateStatus (Zen) or COFVID_STATUS (pre-Zen).
 *
 * \param PState The MSR value.
 * \param Identity The CPU identity.
 * \param Vid Receives bits 21:14 (Zen; 24:17 on 17h models 40h-4Fh and A0h-AFh, bit 25 is bit 8 on 19h models
 * 10h-1Fh, 60h-7Fh and A0h-AFh and on 1Ah) or 15:9 (pre-Zen; bit 20 is bit 7 on 15h models 10h and later and 16h).
 * \return FALSE for an unsupported family.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdPStateVid(
    _In_ ULONG64 PState,
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PUSHORT Vid
    )
{
    if (!PhCpuIdentityIsAmd(Identity))
        return FALSE;

    if (PhpCpuIdentityIsModelRange(Identity, 0x17, 0x40, 0x4F) || PhpCpuIdentityIsModelRange(Identity, 0x17, 0xA0, 0xAF))
    {
        *Vid = (USHORT)((PState >> 17) & 0xFF);
        return TRUE;
    }

    if (PhpIsAmdZen(Identity))
    {
        *Vid = (USHORT)((PState >> 14) & 0xFF);

        if (
            PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
            PhpCpuIdentityIsModelRange(Identity, 0x19, 0x60, 0x7F) ||
            PhpCpuIdentityIsModelRange(Identity, 0x19, 0xA0, 0xAF) ||
            Identity->DisplayFamily == 0x1A
            )
        {
            *Vid |= (USHORT)(((PState >> 25) & 0x1) << 8);
        }

        return TRUE;
    }

    if (PhpIsAmdPreZenPStateLayout(Identity) || Identity->DisplayFamily == 0x12 || Identity->DisplayFamily == 0x14)
    {
        *Vid = (USHORT)((PState >> 9) & 0x7F);

        if ((Identity->DisplayFamily == 0x15 && Identity->DisplayModel >= 0x10) || Identity->DisplayFamily == 0x16)
            *Vid |= (USHORT)(((PState >> 20) & 0x1) << 7);

        return TRUE;
    }

    return FALSE;
}

/**
 * Converts a CPU VID to volts.
 *
 * \param Vid The VID.
 * \param Identity The CPU identity.
 * \return The voltage, or 0 where the encoding is not documented.
 */
FLOAT NTAPI PhAmdCpuVidToVolts(
    _In_ USHORT Vid,
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    if (!PhCpuIdentityIsAmd(Identity))
        return 0.0f;

    if (
        PhpCpuIdentityIsModelRange(Identity, 0x17, 0xA0, 0xAF) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x40, 0x4F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x60, 0xFF) ||
        Identity->DisplayFamily == 0x1A
        )
    {
        if (Vid == 0)
            return 0.0f;

        return 0.245f + 0.005f * (FLOAT)Vid;
    }

    if (
        Identity->DisplayFamily == 0x17 ||
        Identity->DisplayFamily == 0x18 ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x00, 0x0F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x20, 0x5F) ||
        (Identity->DisplayFamily == 0x15 && Identity->DisplayModel >= 0x10) ||
        Identity->DisplayFamily == 0x16
        )
    {
        return 1.55f - 0.00625f * (FLOAT)Vid;
    }

    if (Identity->DisplayFamily >= 0x10 && Identity->DisplayFamily <= 0x15 && Identity->DisplayFamily != 0x13)
        return 1.55f - 0.0125f * (FLOAT)Vid;

    return 0.0f;
}

/**
 * Returns the SMN SVI2 telemetry plane addresses for the core and SoC rails.
 *
 * \param Identity The CPU identity.
 * \param RootCount The number of root complexes (nodes) of the package.
 * \param CoreAddress Receives the core (VDDCR_CPU) plane address.
 * \param SocAddress Receives the SoC (VDDCR_SOC) plane address.
 * \param CoreOnSecondRoot Receives TRUE when the core plane is read from the package's second root complex and
 * the SoC plane from its first, FALSE when both are read from the first.
 * \return FALSE when the model has no known SVI2 plane mapping.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdSviPlaneAddresses(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_ ULONG RootCount,
    _Out_ PULONG CoreAddress,
    _Out_ PULONG SocAddress,
    _Out_ PBOOLEAN CoreOnSecondRoot
    )
{
    static const UCHAR zen1Models[] = { 0x01, 0x08 };

    if (!PhCpuIdentityIsAmd(Identity))
        return FALSE;

    if (
        PhpCpuIdentityIsModel(Identity, 0x17, zen1Models, RTL_NUMBER_OF(zen1Models)) ||
        PhpCpuIdentityIsModel(Identity, 0x18, zen1Models, RTL_NUMBER_OF(zen1Models))
        )
    {
        // More than one node: node 0's first plane is SoC, node 1's core.
        if (RootCount > 1)
        {
            *CoreAddress = PH_AMD_SMN_SVI_PLANE0;
            *SocAddress = PH_AMD_SMN_SVI_PLANE0;
            *CoreOnSecondRoot = TRUE;
            return TRUE;
        }

        *CoreAddress = PH_AMD_SMN_SVI_PLANE0;
        *SocAddress = PH_AMD_SMN_SVI_PLANE1;
        *CoreOnSecondRoot = FALSE;
        return TRUE;
    }

    if (
        (Identity->DisplayFamily == 0x17 && Identity->DisplayModel == 0x31) ||
        PhpCpuIdentityIsModel(Identity, 0x19, zen1Models, RTL_NUMBER_OF(zen1Models))
        )
    {
        *CoreAddress = PH_AMD_SMN_SVI_PLANE0_M30H;
        *SocAddress = PH_AMD_SMN_SVI_PLANE1;
        *CoreOnSecondRoot = FALSE;
        return TRUE;
    }

    if (
        (Identity->DisplayFamily == 0x17 && Identity->DisplayModel == 0x71) ||
        (Identity->DisplayFamily == 0x19 && Identity->DisplayModel == 0x21)
        )
    {
        *CoreAddress = PH_AMD_SMN_SVI_PLANE1;
        *SocAddress = PH_AMD_SMN_SVI_PLANE0;
        *CoreOnSecondRoot = FALSE;
        return TRUE;
    }

    return FALSE;
}

/**
 * Converts an SMN SVI2 telemetry plane register to volts.
 *
 * \param SviTfn The SVI0_TFN register value.
 * \param PlaneAddress The SMN address the telemetry was read from.
 * \param PlaneTelemetry The telemetry register value.
 * \param Volts Receives 3.15 - 0.00625 x VID (bits 24:16).
 * \return FALSE when the plane is flagged unavailable in SVI0_TFN, the read returned the PCI error response, the
 * VID is 0 or the register reads 01F70000h (a rail that is off).
 */
_Success_(return)
BOOLEAN NTAPI PhAmdSviTelemetryToVolts(
    _In_ ULONG SviTfn,
    _In_ ULONG PlaneAddress,
    _In_ ULONG PlaneTelemetry,
    _Out_ PFLOAT Volts
    )
{
    ULONG unavailableBit;

    switch (PlaneAddress)
    {
    case PH_AMD_SMN_SVI_PLANE0:
    case PH_AMD_SMN_SVI_PLANE0_M30H:
        unavailableBit = 1UL << 0;
        break;
    case PH_AMD_SMN_SVI_PLANE1:
        unavailableBit = 1UL << 1;
        break;
    default:
        return FALSE;
    }

    if (SviTfn == ULONG_MAX || PlaneTelemetry == ULONG_MAX)
        return FALSE;
    if (SviTfn & unavailableBit)
        return FALSE;
    if (!((PlaneTelemetry >> 16) & 0x1FF) || PlaneTelemetry == 0x01F70000)
        return FALSE;

    *Volts = 3.15f - 0.00625f * (FLOAT)((PlaneTelemetry >> 16) & 0x1FF);

    return TRUE;
}

/**
 * Converts an SMN SVI2 telemetry plane register to amperes.
 *
 * \param PlaneTelemetry The telemetry register value.
 * \param Factor Amperes per unit of the raw current, which depends on the board.
 * \param Amperes Receives the raw current (bits 7:0) times Factor.
 * \return FALSE when the read returned the PCI error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdSviTelemetryToAmperes(
    _In_ ULONG PlaneTelemetry,
    _In_ FLOAT Factor,
    _Out_ PFLOAT Amperes
    )
{
    if (PlaneTelemetry == ULONG_MAX)
        return FALSE;

    *Amperes = (FLOAT)(PlaneTelemetry & 0xFF) * Factor;

    return TRUE;
}

typedef enum _PHP_AMD_UMC_FORMAT
{
    PhpAmdUmcFormatUnknown,
    PhpAmdUmcFormatDdr4, // DDR4 and LPDDR4: MEMCLK ratio in bits 6:0
    PhpAmdUmcFormatDdr5 // DDR5 and LPDDR5: MEMCLK in bits 15:0, WckRatioMode in bits 27:26
} PHP_AMD_UMC_FORMAT;

/**
 * Determines the DramConfiguration layout of the memory controller generation.
 */
static PHP_AMD_UMC_FORMAT PhpAmdUmcFormat(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    if (!PhCpuIdentityIsAmd(Identity))
        return PhpAmdUmcFormatUnknown;

    if (
        PhpCpuIdentityIsModelRange(Identity, 0x17, 0x00, 0x3F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x18, 0x00, 0x0F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x17, 0x60, 0x7F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x00, 0x0F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x20, 0x2F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x30, 0x3F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x50, 0x5F)
        )
    {
        return PhpAmdUmcFormatDdr4;
    }

    if (
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x40, 0x4F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x60, 0x7F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0xA0, 0xAF) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x00, 0x2F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x40, 0x4F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x60, 0x7F)
        )
    {
        return PhpAmdUmcFormatDdr5;
    }

    return PhpAmdUmcFormatUnknown;
}

/**
 * Retrieves the number of UMC channels to search for an active channel.
 *
 * \param Identity The CPU identity.
 * \param Count Receives the number of channels.
 * \return FALSE when the DramConfiguration layout of the model is unknown.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdUmcChannelCount(
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PULONG Count
    )
{
    if (PhpAmdUmcFormat(Identity) == PhpAmdUmcFormatUnknown)
        return FALSE;

    if (
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0x10, 0x1F) ||
        PhpCpuIdentityIsModelRange(Identity, 0x19, 0xA0, 0xAF) ||
        PhpCpuIdentityIsModelRange(Identity, 0x1A, 0x00, 0x1F)
        )
    {
        *Count = 12;
    }
    else
    {
        *Count = 8;
    }

    return TRUE;
}

/**
 * Determines whether the memory controller generation has the DDR5 register layout.
 *
 * \param Identity The CPU identity.
 * \return TRUE for the DDR5 and LPDDR5 generations.
 */
BOOLEAN NTAPI PhAmdUmcIsDdr5Layout(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    return PhpAmdUmcFormat(Identity) == PhpAmdUmcFormatDdr5;
}

/**
 * Converts UMC DramConfiguration to the memory clock, assuming the nominal 100 MHz reference clock.
 *
 * \param DramConfiguration The register value.
 * \param Identity The CPU identity.
 * \param MemoryClockMhz Receives MEMCLK in MHz.
 * \param DataRate Receives the data rate in MT/s.
 * \return FALSE for an unknown layout, a zero clock or the PCI error response.
 */
_Success_(return)
BOOLEAN NTAPI PhAmdDramConfigurationToMhz(
    _In_ ULONG DramConfiguration,
    _In_ PCPH_CPU_IDENTITY Identity,
    _Out_ PFLOAT MemoryClockMhz,
    _Out_ PFLOAT DataRate
    )
{
    FLOAT mhz;
    ULONG transfers;

    if (DramConfiguration == ULONG_MAX)
        return FALSE;

    switch (PhpAmdUmcFormat(Identity))
    {
    case PhpAmdUmcFormatDdr4:
        {
            mhz = (FLOAT)(DramConfiguration & 0x7F) * 100.0f / 3.0f;
            transfers = 2;
        }
        break;
    case PhpAmdUmcFormatDdr5:
        {
            mhz = (FLOAT)(DramConfiguration & 0xFFFF);

            switch ((DramConfiguration >> 26) & 0x3)
            {
            case 0:
                transfers = 2;
                break;
            case 1:
                transfers = 4;
                break;
            case 2:
                transfers = 8;
                break;
            default:
                return FALSE;
            }
        }
        break;
    default:
        return FALSE;
    }

    if (mhz <= 0.0f)
        return FALSE;

    *MemoryClockMhz = mhz;
    *DataRate = mhz * (FLOAT)transfers;

    return TRUE;
}

// Intel memory clock formats
typedef enum _PHP_INTEL_MEMORY_CLOCK_FORMAT
{
    PhpIntelMemoryClockFormatNone,
    PhpIntelMemoryClockFormatSnb,
    PhpIntelMemoryClockFormatSkl,
    PhpIntelMemoryClockFormatCnl,
    PhpIntelMemoryClockFormatIcl,
    PhpIntelMemoryClockFormatAdl,
    PhpIntelMemoryClockFormatMtl,
    PhpIntelMemoryClockFormatLnl
} PHP_INTEL_MEMORY_CLOCK_FORMAT;

static PHP_INTEL_MEMORY_CLOCK_FORMAT PhpIntelMemoryClockFormat(
    _In_ PCPH_CPU_IDENTITY Identity
    )
{
    static const UCHAR snbModels[] = { 0x2A, 0x3A, 0x3C, 0x45, 0x46, 0x3D, 0x47 };
    static const UCHAR sklModels[] = { 0x4E, 0x5E, 0x8E, 0x9E, 0xA5, 0xA6 };
    static const UCHAR cnlModels[] = { 0x66 };
    static const UCHAR iclModels[] = { 0x7D, 0x7E, 0x9D, 0x8C, 0x8D, 0xA7 };
    static const UCHAR adlModels[] = { 0x97, 0x9A, 0xB7, 0xBA, 0xBF, 0xBE, 0xD7 }; // Alder, Raptor, ADL-N and Bartlett Lake
    static const UCHAR mtlModels[] = { 0xAA, 0xAC, 0xC5, 0xC6, 0xB5, 0xCC, 0xD5 }; // Meteor, Arrow, Panther and Wildcat Lake
    static const UCHAR lnlModels[] = { 0xBD }; // Lunar Lake

    if (!PhCpuIdentityIsIntel(Identity))
        return PhpIntelMemoryClockFormatNone;

    if (PhpCpuIdentityIsModel(Identity, 0x06, snbModels, RTL_NUMBER_OF(snbModels)))
        return PhpIntelMemoryClockFormatSnb;
    if (PhpCpuIdentityIsModel(Identity, 0x06, sklModels, RTL_NUMBER_OF(sklModels)))
        return PhpIntelMemoryClockFormatSkl;
    if (PhpCpuIdentityIsModel(Identity, 0x06, cnlModels, RTL_NUMBER_OF(cnlModels)))
        return PhpIntelMemoryClockFormatCnl;
    if (PhpCpuIdentityIsModel(Identity, 0x06, iclModels, RTL_NUMBER_OF(iclModels)))
        return PhpIntelMemoryClockFormatIcl;
    if (PhpCpuIdentityIsModel(Identity, 0x06, adlModels, RTL_NUMBER_OF(adlModels)))
        return PhpIntelMemoryClockFormatAdl;
    if (PhpCpuIdentityIsModel(Identity, 0x06, mtlModels, RTL_NUMBER_OF(mtlModels)))
        return PhpIntelMemoryClockFormatMtl;
    if (PhpCpuIdentityIsModel(Identity, 0x06, lnlModels, RTL_NUMBER_OF(lnlModels)))
        return PhpIntelMemoryClockFormatLnl;

    return PhpIntelMemoryClockFormatNone;
}

/**
 * Converts BCLK_FREQ (MCHBAR 0x5F60, kHz) to MHz.
 *
 * \return The BCLK in MHz, or 100 when the register is unavailable or outside 50 to 300 MHz.
 */
static FLOAT PhpIntelBclkMhz(
    _In_opt_ PCULONG BclkFreq
    )
{
    if (BclkFreq && *BclkFreq >= 50000 && *BclkFreq <= 300000)
        return (FLOAT)*BclkFreq / 1000.0f;

    return 100.0f;
}

/**
 * Decodes the memory clock from the MCHBAR clock registers of an Intel client host bridge.
 *
 * \param Identity The CPU identity.
 * \param McBiosReq MC_BIOS_REQ (MCHBAR 0x5E00), or NULL when unavailable.
 * \param McBiosData MC_BIOS_DATA (MCHBAR 0x5E04), or NULL when unavailable.
 * \param SaPerfStatus The low dword of SA_PERF_STATUS (MCHBAR 0x5918), or NULL when unavailable.
 * \param BclkFreq BCLK_FREQ (MCHBAR 0x5F60) in kHz, or NULL to assume 100 MHz. Used by the ICL and ADL formats only.
 * \param MemssBiosData MEMSS_PMA_CR_BIOS_DATA (MCHBAR 0x13D10), on Panther and Wildcat Lake a MEMSS_PMA_CR_QCLK_POINT
 * register, or NULL when unavailable. Used by the MTL format only.
 * \param MemoryClockMhz Receives the DRAM clock, half the data rate.
 * \param DataRate Receives the data rate in MT/s.
 * \param Gear Receives the gear (1, 2 or 4), or 0 when the format has none.
 * \return FALSE when the format is unknown, a needed register is unavailable, or the result is implausible.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelMchbarToMemoryClock(
    _In_ PCPH_CPU_IDENTITY Identity,
    _In_opt_ PCULONG McBiosReq,
    _In_opt_ PCULONG McBiosData,
    _In_opt_ PCULONG SaPerfStatus,
    _In_opt_ PCULONG BclkFreq,
    _In_opt_ PCULONG MemssBiosData,
    _Out_ PFLOAT MemoryClockMhz,
    _Out_ PFLOAT DataRate,
    _Out_ PULONG Gear
    )
{
    FLOAT dataRate;
    ULONG gear = 0;

    switch (PhpIntelMemoryClockFormat(Identity))
    {
    case PhpIntelMemoryClockFormatSnb:
        {
            // MT/s = MC_BIOS_DATA[4:0] x (bit 8 ? 100 : 133.33) / 100 x BCLK x 2
            if (!McBiosData)
                return FALSE;

            dataRate = (FLOAT)(*McBiosData & 0x1F) * ((*McBiosData & 0x100) ? 100.0f : 400.0f / 3.0f) * 2.0f;
        }
        break;
    case PhpIntelMemoryClockFormatSkl:
        {
            // MT/s = SA_PERF_STATUS[6:0] x (bit 7 ? 100 : 133.33)
            if (!SaPerfStatus || !(*SaPerfStatus & 0x7F))
                return FALSE;

            dataRate = (FLOAT)(*SaPerfStatus & 0x7F) * ((*SaPerfStatus & 0x80) ? 100.0f : 400.0f / 3.0f);
        }
        break;
    case PhpIntelMemoryClockFormatCnl:
        {
            // MT/s = SA_PERF_STATUS[8:2] x (bit 9 ? 100 : 133.33)
            if (!SaPerfStatus || !((*SaPerfStatus >> 2) & 0x7F))
                return FALSE;

            dataRate = (FLOAT)((*SaPerfStatus >> 2) & 0x7F) * ((*SaPerfStatus & 0x200) ? 100.0f : 400.0f / 3.0f);
        }
        break;
    case PhpIntelMemoryClockFormatIcl:
        {
            // MT/s = MC_BIOS_DATA[7:0] x BCLK x (bit 16 ? 2 : 1) x ([11:8] == 0 ? 133.33 / 100 : 1)
            if (!McBiosData)
                return FALSE;

            gear = (*McBiosData & 0x10000) ? 2 : 1;
            dataRate = (FLOAT)(*McBiosData & 0xFF) * PhpIntelBclkMhz(BclkFreq) * (FLOAT)gear;

            if (!(*McBiosData & 0xF00))
                dataRate *= 4.0f / 3.0f;
        }
        break;
    case PhpIntelMemoryClockFormatAdl:
        {
            // MT/s = SA_PERF_STATUS[9:2] x BCLK << MC_BIOS_DATA[13:12] x (MC_BIOS_DATA[11:8] == 0 ? 133.33 / 100 : 1)
            if (!SaPerfStatus || !McBiosData || ((*McBiosData >> 12) & 0x3) == 0x3)
                return FALSE;

            gear = 1UL << ((*McBiosData >> 12) & 0x3);
            dataRate = (FLOAT)((*SaPerfStatus >> 2) & 0xFF) * PhpIntelBclkMhz(BclkFreq) * (FLOAT)gear;

            if (!(*McBiosData & 0xF00))
                dataRate *= 4.0f / 3.0f;
        }
        break;
    case PhpIntelMemoryClockFormatMtl:
        {
            // MT/s = MEMSS_PMA_CR_BIOS_DATA[7:0] x 33.33 (QCLK) x (bit 8 ? 4 : 2) x 2; locked after training
            if (!MemssBiosData)
                return FALSE;

            gear = (*MemssBiosData & 0x100) ? 4 : 2;
            dataRate = (FLOAT)(*MemssBiosData & 0xFF) * (100.0f / 3.0f) * (FLOAT)gear * 2.0f;
        }
        break;
    case PhpIntelMemoryClockFormatLnl:
        {
            // MT/s = SA_PERF_STATUS0[9:2] x 33.33 (QCLK) x (1 << [11:10]) x 2; valid after training
            if (!SaPerfStatus || ((*SaPerfStatus >> 10) & 0x3) == 0x3)
                return FALSE;

            gear = 1UL << ((*SaPerfStatus >> 10) & 0x3);
            dataRate = (FLOAT)((*SaPerfStatus >> 2) & 0xFF) * (100.0f / 3.0f) * (FLOAT)gear * 2.0f;
        }
        break;
    default:
        return FALSE;
    }

    if (dataRate < 800.0f || dataRate > 12000.0f)
        return FALSE;

    *MemoryClockMhz = dataRate / 2.0f;
    *DataRate = dataRate;
    *Gear = gear;

    return TRUE;
}

/**
 * Decodes a processor-thermal temperature register (package, PP0 or PP1).
 *
 * \param Temperature The register value; bits 7:0 are degrees Celsius.
 * \param Celsius Receives the temperature.
 * \return FALSE for zero, all ones or a value above 150 degrees.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelMmioTemperatureToCelsius(
    _In_ ULONG Temperature,
    _Out_ PFLOAT Celsius
    )
{
    ULONG value;

    if (Temperature == ULONG_MAX)
        return FALSE;

    value = Temperature & 0xFF;

    if (value == 0 || value > 150)
        return FALSE;

    *Celsius = (FLOAT)value;
    return TRUE;
}

/**
 * Decodes the TEMP register of the Intel PCH thermal sensor.
 *
 * \param Temp The register value.
 * \param Celsius Receives (Temp & 0x1FF) / 2 - 50.
 * \return FALSE for all ones or a value outside -40 to 150 degrees.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelPchTemperatureToCelsius(
    _In_ USHORT Temp,
    _Out_ PFLOAT Celsius
    )
{
    FLOAT celsius;

    if (Temp == USHRT_MAX)
        return FALSE;

    celsius = (FLOAT)(Temp & 0x1FF) / 2.0f - 50.0f;

    if (celsius < -40.0f || celsius > 150.0f)
        return FALSE;

    *Celsius = celsius;
    return TRUE;
}

/**
 * Decodes a temperature byte the older Intel PCH thermal function reports.
 *
 * \param Value The byte, in whole degrees.
 * \param Celsius Receives Value.
 * \return FALSE for 00h, 01h, 90h and FFh, which are no reading.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelPchReportedTemperatureToCelsius(
    _In_ UCHAR Value,
    _Out_ PFLOAT Celsius
    )
{
    if (Value == 0x00 || Value == 0x01 || Value == 0x90 || Value == 0xFF)
        return FALSE;

    *Celsius = (FLOAT)Value;
    return TRUE;
}

/**
 * Decodes the thermometer read byte of the older Intel PCH thermal function.
 *
 * \param Thermometer The byte; bits 6:0 are the reading v.
 * \param Celsius Receives 0.0012 v v - 0.8667 v + 134.2.
 * \return FALSE when v is 0.
 */
_Success_(return)
BOOLEAN NTAPI PhIntelPchThermometerToCelsius(
    _In_ UCHAR Thermometer,
    _Out_ PFLOAT Celsius
    )
{
    FLOAT v = (FLOAT)(Thermometer & 0x7F);

    if (v == 0.0f)
        return FALSE;

    *Celsius = 0.0012f * v * v - 0.8667f * v + 134.2f;
    return TRUE;
}

/**
 * Computes the effective clock, including idle time, from an APERF delta.
 *
 * \param DeltaAperf The APERF delta.
 * \param Seconds The interval of the delta in seconds.
 * \return DeltaAperf / Seconds in MHz, or 0 when Seconds is not positive.
 */
FLOAT NTAPI PhEffectiveMhzFromAperf(
    _In_ ULONG64 DeltaAperf,
    _In_ FLOAT Seconds
    )
{
    if (Seconds <= 0.0f)
        return 0.0f;

    return (FLOAT)DeltaAperf / Seconds / 1000000.0f;
}

/**
 * Computes the active (non-idle) clock from APERF/MPERF deltas.
 *
 * \param DeltaAperf The APERF delta.
 * \param DeltaMperf The MPERF delta.
 * \param TscMhz The MPERF frequency in MHz.
 * \return TscMhz x DeltaAperf / DeltaMperf, or 0 when DeltaMperf is 0.
 */
FLOAT NTAPI PhActiveMhzFromAperfMperf(
    _In_ ULONG64 DeltaAperf,
    _In_ ULONG64 DeltaMperf,
    _In_ FLOAT TscMhz
    )
{
    if (DeltaMperf == 0)
        return 0.0f;

    return TscMhz * (FLOAT)DeltaAperf / (FLOAT)DeltaMperf;
}

/**
 * Computes the clocks of an Arm core from two samples of its cycle counters.
 *
 * \details Each sample must be read back to back on the core.
 *
 * \param Last The earlier sample.
 * \param Current The later sample.
 * \param CounterHz The system counter frequency (CNTFRQ_EL0).
 * \param Constant TRUE when ConstantCycles holds CNT_CYCLES, FALSE when only Cycles is read.
 * \param EffectiveMhz Receives the cycles over the interval, including idle time.
 * \param ActiveMhz Receives the clock while not idle; 0 without Constant.
 * \return PhArmClockValid, PhArmClockStalled or PhArmClockInvalid.
 */
_Success_(return == PhArmClockValid)
PH_ARM_CLOCK_STATUS NTAPI PhArmCycleClocks(
    _In_ PCPH_ARM_CYCLE_SAMPLE Last,
    _In_ PCPH_ARM_CYCLE_SAMPLE Current,
    _In_ ULONG64 CounterHz,
    _In_ BOOLEAN Constant,
    _Out_ PFLOAT EffectiveMhz,
    _Out_ PFLOAT ActiveMhz
    )
{
    ULONG64 deltaCounter;
    ULONG64 deltaCycles;
    ULONG64 deltaConstant;
    FLOAT effectiveMhz;
    FLOAT activeMhz;

    if (CounterHz == 0)
        return PhArmClockInvalid;
    if (Current->Counter <= Last->Counter || Current->Cycles < Last->Cycles)
        return PhArmClockInvalid;
    if (Constant && Current->ConstantCycles < Last->ConstantCycles)
        return PhArmClockInvalid;

    deltaCounter = Current->Counter - Last->Counter;
    deltaCycles = Current->Cycles - Last->Cycles;
    deltaConstant = Constant ? Current->ConstantCycles - Last->ConstantCycles : 0;

    if (deltaCycles == 0 || (Constant && deltaConstant == 0))
        return PhArmClockStalled;

    // CNT_CYCLES cannot outrun the system counter; allow 1% read skew.
    if (deltaConstant > deltaCounter + deltaCounter / 100)
        return PhArmClockInvalid;

    effectiveMhz = PhEffectiveMhzFromAperf(deltaCycles, (FLOAT)deltaCounter / (FLOAT)CounterHz);
    activeMhz = Constant ? PhActiveMhzFromAperfMperf(deltaCycles, deltaConstant, (FLOAT)CounterHz / 1000000.0f) : 0.0f;

    if (effectiveMhz > PH_ARM_MAX_CLOCK_MHZ || activeMhz > PH_ARM_MAX_CLOCK_MHZ)
        return PhArmClockInvalid;

    *EffectiveMhz = effectiveMhz;
    *ActiveMhz = activeMhz;

    return PhArmClockValid;
}
