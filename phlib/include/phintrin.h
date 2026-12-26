/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s    2023
 *     dmex     2023-2026
 *
 */

/**
 * Intrinsics and SIMD wrapper header for cross-platform support.
 *
 * This header provides a unified interface for SIMD (Single Instruction Multiple Data) operations
 * and intrinsic functions across different platforms and architectures. It abstracts platform-specific
 * differences between ARM64 (using NEON) and x86/x64 (using SSE2, SSE4.2, AVX, AVX2) instruction sets.
 *
 * Key Features:
 * - Population count (bit counting) operations for 32-bit and 64-bit integers
 * - 128-bit integer vector operations (load, store, compare, arithmetic, bitwise)
 * - 128-bit floating-point vector operations (arithmetic, conversion, manipulation)
 * - Cross-platform type definitions (PH_INT128, PH_FLOAT128)
 * - ISA (Instruction Set Architecture) feature detection for x86/x64
 *
 * Platform Support:
 * - ARM64: Uses ARM NEON intrinsics via <arm_acle.h>
 * - x86/x64: Uses SSE2, SSE4.2, AVX, AVX2 intrinsics via <intrin.h>
 *
 * Design Patterns:
 * - All functions are marked FORCEINLINE for performance-critical operations
 * - Conditional compilation (#ifdef _ARM64_) selects appropriate intrinsics per platform
 * - Operations support various element sizes: 8-bit, 16-bit, 32-bit, and 64-bit lanes
 * - Memory operations support both aligned and unaligned access variants
 *
 * \note Runtime ISA feature detection on x86/x64 uses MSCRT-provided __isa_available and __isa_enabled variables.
 * \warning Some operations require specific CPU features (SSE4.2 for popcnt, AVX2 for advanced operations).
 */

#ifndef _PH_PHINTRIN_H
#define _PH_PHINTRIN_H

#include <intrin.h>

#if defined(_M_ARM64) && defined(__clang__)
#include <arm_acle.h>
#include <arm_neon.h>
#endif

#ifdef _M_ARM64
#ifndef ARM64_SYSREG
#define ARM64_SYSREG(op0, op1, crn, crm, op2) \
    (((op0 & 1) << 14) | ((op1) << 11) | ((crn) << 7) | ((crm) << 3) | (op2))
#endif

#ifndef ARM64_RNDRRS
#define ARM64_RNDRRS ARM64_SYSREG(3, 3, 2, 4, 1)
#endif

#ifndef ARM64_RNDR
#define ARM64_RNDR ARM64_SYSREG(3, 3, 2, 4, 0)
#endif

#ifndef ARM64_NZCV
#define ARM64_NZCV ARM64_SYSREG(3, 3, 4, 2, 0)
#endif

#ifndef ARM64_PMUSERENR_EL0
#define ARM64_PMUSERENR_EL0 ARM64_SYSREG(3, 3, 9, 14, 0)
#endif

#ifndef NZCV_Z
#define NZCV_Z 0x40000000
#endif

FORCEINLINE
BOOLEAN
PhArm64ReadRandomNumber64(
    _Out_ PULONG64 Number
    )
{
#if defined(__clang__) && defined(__ARM_FEATURE_RNG)
    ULONG64 value;

    // __rndrrs returns zero on success and non-zero when entropy is unavailable.
    if (__rndrrs(&value) != 0)
        return FALSE;

    *Number = value;
    return TRUE;
#else
    ULONG64 value;
    ULONG flags;

    value = (ULONG64)_ReadStatusReg(ARM64_RNDRRS);
    flags = (ULONG)_ReadStatusReg(ARM64_NZCV);

    // RNDRRS clears Z on success and sets Z when entropy is unavailable.
    if (FlagOn(flags, NZCV_Z))
        return FALSE;

    *Number = value;
    return TRUE;
#endif
}
#endif

// ClangCL x86/x64 builds enable SSSE3, SSE4.2, AVX2, FMA, BMI1/BMI2, LZCNT,
// AVX-512 (F/CD/BW/DQ/VL/VBMI/VPOPCNTDQ), PCLMUL, VPCLMUL, RDRAND, RDSEED and RDPID
// project-wide (Common.User.props), so intrinsics need no per-function target attributes.
// Clang may then use these instructions anywhere, so such builds require a CPU that
// supports all of them. MSVC needs no flags.
#if defined(__clang__) && !defined(_M_ARM64) && !defined(_ARM64_)
#if !defined(__SSSE3__) || !defined(__SSE4_2__) || !defined(__AVX2__) || !defined(__FMA__) || \
    !defined(__BMI__) || !defined(__BMI2__) || !defined(__LZCNT__) || \
    !defined(__AVX512F__) || !defined(__AVX512CD__) || !defined(__AVX512BW__) || \
    !defined(__AVX512DQ__) || !defined(__AVX512VL__) || !defined(__AVX512VBMI__) || \
    !defined(__AVX512VPOPCNTDQ__) || !defined(__PCLMUL__) || !defined(__VPCLMULQDQ__) || \
    !defined(__RDRND__) || !defined(__RDSEED__) || !defined(__RDPID__)
#error ClangCL x86/x64 builds require the instruction set flags from Common.User.props.
#endif
#endif

#define PH_CPUID_FEATURE_INITIALIZED     0x80000000UL

EXTERN_C
PHLIBAPI
ULONG
NTAPI
PhDetectCpuIdFeaturesSlow(
    _Inout_ volatile LONG* FeaturesCache
    );

#ifdef _ARM64_
#define PhHasIntrinsics TRUE
#define PhHasPopulationCount TRUE
#define PhHasAVX FALSE
#define PhHasFMA TRUE
#define PhHasAVX512 FALSE
#define PhHasAVX512CD FALSE
#define PhHasAVX512VBMI FALSE
#define PhHasAVX512VPOPCNTDQ FALSE
#define PhHasSSSE3 FALSE
#define PhHasPCLMUL FALSE
#define PhHasVPCLMUL FALSE
#define PhHasBMI1 FALSE
#define PhHasBMI2 FALSE
#define PhHasLZCNT FALSE
#define PhHasRDSEED FALSE
#define PhHasRDRAND PhIsProcessorFeaturePresent(PF_RDRAND_INSTRUCTION_AVAILABLE)
#define PhHasSSE42 FALSE
// Byte-shuffle (PhShuffleINT128by8) is baseline on AArch64 NEON (vqtbl1q_u8).
#define PhHasShuffleBytes TRUE
#else
/**
 * \var __isa_available
 *
 * External variable indicating the availability of ISA (Instruction Set Architecture) features.
 *
 * \note This is an external variable initialized by the MSCRT (Microsoft C Runtime).
 */
EXTERN_C int __isa_available;
#define ISA_AVAILABLE_X86 0
#define ISA_AVAILABLE_SSE2 1
#define ISA_AVAILABLE_SSE42 2
#define ISA_AVAILABLE_AVX 3
#define ISA_AVAILABLE_ENFSTRG 4
#define ISA_AVAILABLE_AVX2 5
#define ISA_AVAILABLE_AVX512 6

#define ISA_AVAILABLE_ARMNT 0
#define ISA_AVAILABLE_NEON 1
#define ISA_AVAILABLE_NEON_ARM64 2

/**
 * \var __isa_enabled
 *
 * External variable indicating which ISA (Instruction Set Architecture)
 * extensions are enabled and available on the current system (e.g., SSE, AVX, etc.).
 *
 * \note This is an external variable initialized by the MSCRT (Microsoft C Runtime).
 */
EXTERN_C long __isa_enabled;
#define ISA_ENABLED_X86 0x00000001
#define ISA_ENABLED_SSE2 0x00000002
#define ISA_ENABLED_SSE42 0x00000004
#define ISA_ENABLED_AVX 0x00000008
//#define ISA_ENABLED_ENFSTRG 0x00000010
#define ISA_ENABLED_AVX2 0x00000020
#define ISA_ENABLED_AVX512 0x00000040

#ifdef _M_IX86
#define PhHasIntrinsics \
    FlagOn(__isa_enabled, ISA_ENABLED_SSE2)
#else
#define PhHasIntrinsics TRUE
#endif
#define PhHasPopulationCount \
    FlagOn(__isa_enabled, ISA_ENABLED_SSE42)
#define PhHasSSE42 \
    FlagOn(__isa_enabled, ISA_ENABLED_SSE42)
#define PhHasAVX \
    FlagOn(__isa_enabled, ISA_ENABLED_AVX2)
#define PhHasAVX512 \
    FlagOn(__isa_enabled, ISA_ENABLED_AVX512)

#define PH_CPUID_FEATURE_PCLMUL          0x00000001UL
#define PH_CPUID_FEATURE_FMA             0x00000002UL
#define PH_CPUID_FEATURE_BMI1            0x00000004UL
#define PH_CPUID_FEATURE_BMI2            0x00000008UL
#define PH_CPUID_FEATURE_RDSEED          0x00000010UL
#define PH_CPUID_FEATURE_AVX512CD        0x00000020UL
#define PH_CPUID_FEATURE_AVX512VBMI      0x00000040UL
#define PH_CPUID_FEATURE_VPCLMUL         0x00000080UL
#define PH_CPUID_FEATURE_AVX512VPOPCNTDQ 0x00000100UL
#define PH_CPUID_FEATURE_LZCNT           0x00000200UL
#define PH_CPUID_FEATURE_RDRAND          0x00000400UL
FORCEINLINE
ULONG
PhpGetCpuIdFeaturesOnce(
    VOID
    )
{
    static ULONG features = 0;
    ULONG current;
    
    current = ReadULongAcquire(&features);

    if (current == 0)
    {
        current = PhDetectCpuIdFeaturesSlow((volatile LONG*)&features);
    }

    return current;
}

#define PhHasFMA (PhHasAVX && FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_FMA))
#define PhHasBMI1 FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_BMI1)
#define PhHasBMI2 FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_BMI2)
#define PhHasLZCNT FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_LZCNT)
#define PhHasRDSEED FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_RDSEED)
#define PhHasRDRAND FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_RDRAND)
#define PhHasAVX512CD (PhHasAVX512 && FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_AVX512CD))
#define PhHasAVX512VBMI (PhHasAVX512 && FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_AVX512VBMI))
#define PhHasAVX512VPOPCNTDQ (PhHasAVX512 && FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_AVX512VPOPCNTDQ))

/**
 * \def PhHasSSSE3
 *
 * Reports whether SSSE3 (Supplemental SSE3) is available, which provides
 * the _mm_shuffle_epi8 / pshufb instruction used by the hex-conversion,
 * base64, and string-classifier vector paths.
 */
#define PhHasSSSE3 \
    FlagOn(__isa_enabled, ISA_ENABLED_SSE42)

/**
 * \def PhHasShuffleBytes
 *
 * Reports whether the byte-shuffle wrapper PhShuffleINT128by8 is usable. On
 * x86/x64 this maps to _mm_shuffle_epi8 and therefore requires SSSE3; on ARM64
 * it maps to vqtbl1q_u8 which is baseline NEON (see the _ARM64_ branch above).
 */
#define PhHasShuffleBytes PhHasSSSE3

#define PhHasPCLMUL FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_PCLMUL)
#define PhHasVPCLMUL (PhHasAVX512 && FlagOn(PhpGetCpuIdFeaturesOnce(), PH_CPUID_FEATURE_VPCLMUL))

#endif

/**
 * \var __favor
 *
 * External variable indicating performance features that are enabled in the processor.
 *
 * \note This is an external variable initialized by the MSCRT (Microsoft C Runtime).
 */
extern long __favor;
#if defined(_M_IX86)
#define ISA_FAVOR_ATOM    0
#define ISA_FAVOR_ENFSTRG 1 // Enhanced Fast Strings rep movb/stob
#elif defined(_M_AMD64)
#define ISA_FAVOR_ATOM    0
#define ISA_FAVOR_ENFSTRG 1 // Enhanced Fast Strings rep movb/stob
#define ISA_FAVOR_SMSTRG  2 // use rep movb/stob for small counts
#endif

/**
 * Counts the number of set bits in a 32-bit unsigned integer.
 *
 * This function calculates the population count (Hamming weight) of the given
 * 32-bit value, returning the total number of '1' bits present in its binary
 * representation.
 *
 * \param[in] Value The 32-bit unsigned integer to count bits from.
 * \return The number of set bits in the input value.
 * \remarks
 * On ARM64 platforms, this function uses the native _CountOneBits intrinsic.
 * On other platforms (x86/x64), it uses the SSE4.2 _mm_popcnt_u32 intrinsic.
 * Both provide efficient hardware-accelerated bit counting when available.
 */
FORCEINLINE
ULONG
PhPopulationCount32(
    _In_ ULONG Value
    )
{
#ifdef _ARM64_
    return _CountOneBits(Value);
#elif defined(__clang__)
    return (ULONG)__builtin_popcount(Value);
#else
    return (ULONG)_mm_popcnt_u32(Value);
#endif
}

#ifdef _WIN64
/**
 * Counts the number of set bits (population count) in a 64-bit unsigned integer.
 *
 * This function calculates the Hamming weight (number of 1-bits) in the given 64-bit value.
 * It uses platform-specific intrinsics for optimal performance:
 * - On ARM64: uses _CountOneBits64() intrinsic
 * - On other platforms: uses SSE4.2 _mm_popcnt_u64() intrinsic
 *
 * \param[in] Value The 64-bit unsigned integer to count bits in.
 * \return The number of set bits (1s) in the Value parameter.
 * \note This function requires SSE4.2 support on x86/x64 platforms or ARM64 platform.
 * \see _CountOneBits64, _mm_popcnt_u64
 */
FORCEINLINE
ULONG64
PhPopulationCount64(
    _In_ ULONG64 Value
    )
{
#ifdef _ARM64_
    return _CountOneBits64(Value);
#elif defined(__clang__)
    return (ULONG64)__builtin_popcountll(Value);
#else
    return (ULONG64)_mm_popcnt_u64(Value);
#endif
}
#endif

#ifdef _ARM64_
typedef int64x2_t PH_INT128;
typedef float32x4_t PH_FLOAT128;
typedef struct _PH_INT256
{
    PH_INT128 Low;
    PH_INT128 High;
} PH_INT256;
#else
typedef __m128i PH_INT128;
typedef __m128  PH_FLOAT128;
typedef __m256i PH_INT256;
#endif

typedef PH_INT128* PPH_INT128;
typedef PH_FLOAT128* PPH_FLOAT128;
typedef PH_INT256* PPH_INT256;

/**
 * The PhSetZeroINT128 function initializes a 128-bit integer
 * value to zero using platform-specific intrinsic functions.
 *
 * \return A PH_INT128 value with all bits set to zero.
 */
FORCEINLINE
PH_INT128
PhSetZeroINT128(
    VOID
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s32(vdupq_n_s32(0));
#else
    return _mm_setzero_si128();
#endif
}

/**
 * Loads a 128-bit integer value from an unaligned memory address.
 *
 * This function reads a 128-bit value from memory without requiring the memory
 * address to be aligned.
 *
 * \param[in] Memory Pointer to the memory location to load from. Does not need to be aligned.
 * \return A PH_INT128 value loaded from the specified memory address.
 * \remarks This is useful when the alignment of the source data cannot be guaranteed.
 */
FORCEINLINE
PH_INT128
PhLoadINT128U(
    _In_reads_bytes_(4 * sizeof(LONG)) PLONG Memory
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s32(vld1q_s32((const int32_t*)Memory));
#else
    return _mm_loadu_si128((__m128i const*)Memory);
#endif
}

/**
 * Loads a 128-bit integer value from an aligned memory address.
 *
 * \param[in] Memory Pointer to the memory location to load from. Must be 16-byte aligned.
 * \return A PH_INT128 value loaded from the specified memory address.
 * \remarks The memory address must be properly aligned for optimal performance.
 */
FORCEINLINE
PH_INT128
PhLoadINT128(
    _In_reads_bytes_(4 * sizeof(LONG)) PLONG Memory
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s32(vld1q_s32((const int32_t*)Memory));
#else
    return _mm_load_si128((__m128i const*)Memory);
#endif
}

/**
 * The PhStoreINT128 function stores a 128-bit integer value to the specified target address.
 *
 * \param[out] Target A pointer to a memory location where the 128-bit value will be stored.
 * Must be aligned to at least 16 bytes and writable for 16 bytes (4 * sizeof(LONG)).
 * \param[in] Value The 128-bit integer value to be stored.
 */
FORCEINLINE
VOID
PhStoreINT128(
    _Out_writes_bytes_(4 * sizeof(LONG)) PLONG Target,
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    vst1q_s32((int32_t*)Target, vreinterpretq_s32_s64(Value));
#else
    _mm_store_si128((__m128i*)Target, Value);
#endif
}

/**
 * The PhStoreINT128U function stores a 128-bit integer value to the specified unaligned target address
 * without alignment requirements.
 *
 * \param[out] Target A pointer to a memory location where the 128-bit value will be stored.
 * The memory does not need to be aligned and must be at least 4 * sizeof(LONG) bytes.
 * \param[in] Value The 128-bit integer value to store.
 */
FORCEINLINE
VOID
PhStoreINT128U(
    _Out_writes_bytes_(4 * sizeof(LONG)) PLONG Target,
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    vst1q_s32((int32_t*)Target, vreinterpretq_s32_s64(Value));
#else
    _mm_storeu_si128((__m128i*)Target, Value);
#endif
}

/**
 * Loads a 64-bit integer value from an unaligned memory address and zero-extends it to 128-bit.
 *
 * \param[in] Memory Pointer to the memory location to load from.
 * \return A PH_INT128 value loaded from the specified memory address.
 */
FORCEINLINE
PH_INT128
PhLoadINT64To128U(
    _In_reads_bytes_(sizeof(LONG64)) const VOID* Memory
    )
{
#ifdef _ARM64_
    return vcombine_s64(vld1_s64((const int64_t*)Memory), vdup_n_s64(0));
#else
    return _mm_loadl_epi64((__m128i const*)Memory);
#endif
}

/**
 * Zero-extends 8-bit unsigned integers in a 128-bit vector to 16-bit integers in a 256-bit vector.
 *
 * \param[in] Value A 128-bit vector containing 16 8-bit unsigned integers.
 * \return A 256-bit vector containing 16 16-bit integers.
 */
FORCEINLINE
PH_INT256
PhZeroExtendINT128ToINT256(
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    PH_INT256 result;
    uint8x16_t val = vreinterpretq_u8_s64(Value);
    result.Low = vreinterpretq_s64_u16(vmovl_u8(vget_low_u8(val)));
    result.High = vreinterpretq_s64_u16(vmovl_u8(vget_high_u8(val)));
    return result;
#else
    return _mm256_cvtepu8_epi16(Value);
#endif
}

/**
 * Stores a 256-bit integer value to the specified unaligned target address.
 *
 * \param[out] Target A pointer to a memory location where the 256-bit value will be stored.
 * \param[in] Value The 256-bit integer value to store.
 */
FORCEINLINE
VOID
PhStoreINT256U(
    _Out_writes_bytes_(32) PVOID Target,
    _In_ PH_INT256 Value
    )
{
#ifdef _ARM64_
    vst1q_s32((int32_t*)Target, vreinterpretq_s32_s64(Value.Low));
    vst1q_s32((int32_t*)Target + 4, vreinterpretq_s32_s64(Value.High));
#else
    _mm256_storeu_si256((__m256i*)Target, Value);
#endif
}

/**
 * Zeroes the upper 128 bits of all YMM registers to avoid AVX-SSE transition penalties.
 */
FORCEINLINE
VOID
PhZeroUpper(
    VOID
    )
{
#ifdef _ARM64_
    // No-op on ARM64
#elif defined(__clang__)
    // Clang inserts vzeroupper itself when leaving AVX code.
#else
    _mm256_zeroupper();
#endif
}

/**
 * Compares two 128-bit integers element-wise for equality using 16-bit signed integer elements.
 *
 * \param Left The left operand as a 128-bit integer.
 * \param Right The right operand as a 128-bit integer.
 * \return A 128-bit integer where each 16-bit element is set to all 1s (0xFFFF) if the
 * corresponding elements in Left and Right are equal, or all 0s (0x0000) if they are not equal.
 */
FORCEINLINE
PH_INT128
PhCompareEqINT128by16(
    _In_ PH_INT128 Left,
    _In_ PH_INT128 Right
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u16(vceqq_s16(vreinterpretq_s16_s64(Left), vreinterpretq_s16_s64(Right)));
#else
    return _mm_cmpeq_epi16(Left, Right);
#endif
}

/**
 * Compares two 128-bit integer vectors element-wise for equality using 32-bit elements.
 *
 * \param[in] Left Left operand vector.
 * \param[in] Right Right operand vector.
 * \return A PH_INT128 where each 32-bit lane is 0xFFFFFFFF if equal, otherwise 0.
 */
FORCEINLINE
PH_INT128
PhCompareEqINT128by32(
    _In_ PH_INT128 Left,
    _In_ PH_INT128 Right
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u32(vceqq_s32(vreinterpretq_s32_s64(Left), vreinterpretq_s32_s64(Right)));
#else
    return _mm_cmpeq_epi32(Left, Right);
#endif
}

/**
 * Creates a movemask from the top bit of each 8-bit lane in a 128-bit vector.
 *
 * \param[in] Value Input vector.
 * \return A mask in the low 16 bits where bit i corresponds to the top bit of byte i.
 */
FORCEINLINE
ULONG
PhMoveMaskINT128by8(
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    uint8x16_t input = vreinterpretq_u8_s64(Value);
    uint16x8_t high_bits = vreinterpretq_u16_u8(vshrq_n_u8(input, 7));
    uint32x4_t paired16 = vreinterpretq_u32_u16(vsraq_n_u16(high_bits, high_bits, 7));
    uint64x2_t paired32 = vreinterpretq_u64_u32(vsraq_n_u32(paired16, paired16, 14));
    uint8x16_t paired64 = vreinterpretq_u8_u64(vsraq_n_u64(paired32, paired32, 28));
    return vgetq_lane_u8(paired64, 0) | ((ULONG)vgetq_lane_u8(paired64, 8) << 8);
#else
    return (ULONG)_mm_movemask_epi8(Value);
#endif
}

/**
 * Compares two 128-bit integers element-wise for equality using 8-bit elements.
 *
 * \param[in] Left The left operand as a 128-bit integer.
 * \param[in] Right The right operand as a 128-bit integer.
 * \return A PH_INT128 where each 8-bit lane is 0xFF if the corresponding bytes
 * in Left and Right are equal, otherwise 0x00.
 */
FORCEINLINE
PH_INT128
PhCompareEqINT128by8(
    _In_ PH_INT128 Left,
    _In_ PH_INT128 Right
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vceqq_u8(
        vreinterpretq_u8_s64(Left),
        vreinterpretq_u8_s64(Right)
        ));
#else
    return _mm_cmpeq_epi8(Left, Right);
#endif
}

/**
 * Loads a 256-bit integer value from the specified unaligned source address.
 *
 * \param[in] Source A pointer to the memory location to load from.
 * \return A PH_INT256 value loaded from the specified memory address.
 */
FORCEINLINE
PH_INT256
PhLoadINT256U(
    _In_reads_bytes_(32) PVOID Source
    )
{
#ifdef _ARM64_
    PH_INT256 result;
    result.Low = vld1q_s64((int64_t const*)Source);
    result.High = vld1q_s64((int64_t const*)Source + 2);
    return result;
#else
    return _mm256_loadu_si256((__m256i const*)Source);
#endif
}

/**
 * Compares two 256-bit integers element-wise for equality using 8-bit elements.
 *
 * \param[in] Left The left operand as a 256-bit integer.
 * \param[in] Right The right operand as a 256-bit integer.
 * \return A PH_INT256 where each 8-bit lane is 0xFF if the corresponding bytes
 * in Left and Right are equal, otherwise 0x00.
 */
FORCEINLINE
PH_INT256
PhCompareEqINT256by8(
    _In_ PH_INT256 Left,
    _In_ PH_INT256 Right
    )
{
#ifdef _ARM64_
    PH_INT256 result;
    result.Low = PhCompareEqINT128by8(Left.Low, Right.Low);
    result.High = PhCompareEqINT128by8(Left.High, Right.High);
    return result;
#else
    return _mm256_cmpeq_epi8(Left, Right);
#endif
}

/**
 * Creates a movemask from the top bit of each 8-bit lane in a 256-bit vector.
 *
 * \param[in] Value Input vector.
 * \return A 32-bit mask where bit i corresponds to the top bit of byte i.
 */
FORCEINLINE
ULONG
PhMoveMaskINT256by8(
    _In_ PH_INT256 Value
    )
{
#ifdef _ARM64_
    return PhMoveMaskINT128by8(Value.Low) | (PhMoveMaskINT128by8(Value.High) << 16);
#else
    return (ULONG)_mm256_movemask_epi8(Value);
#endif
}

/**
 * Broadcasts a single float into all lanes of a 128-bit float vector.
 *
 * \param[in] Value Float value to broadcast.
 * \return A PH_FLOAT128 containing Value in every lane.
 */
FORCEINLINE
PH_FLOAT128
PhSetFLOAT128bySingle(
    _In_ FLOAT Value
    )
{
#ifdef _ARM64_
    return vdupq_n_f32(Value);
#else
    return _mm_set1_ps(Value);
#endif
}

/**
 * Broadcasts a signed byte into every byte lane.
 */
FORCEINLINE
PH_INT128
PhSetINT128by8(
    _In_ CHAR Value
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s8(vdupq_n_s8(Value));
#else
    return _mm_set1_epi8(Value);
#endif
}

/**
 * Sets byte lanes in increasing order (Byte0 is the lowest lane).
 */
FORCEINLINE
PH_INT128
PhSetReverseINT128by8(
    _In_ CHAR Byte0,
    _In_ CHAR Byte1,
    _In_ CHAR Byte2,
    _In_ CHAR Byte3,
    _In_ CHAR Byte4,
    _In_ CHAR Byte5,
    _In_ CHAR Byte6,
    _In_ CHAR Byte7,
    _In_ CHAR Byte8,
    _In_ CHAR Byte9,
    _In_ CHAR Byte10,
    _In_ CHAR Byte11,
    _In_ CHAR Byte12,
    _In_ CHAR Byte13,
    _In_ CHAR Byte14,
    _In_ CHAR Byte15
    )
{
#ifdef _ARM64_
    const CHAR bytes[16] = { Byte0, Byte1, Byte2, Byte3, Byte4, Byte5, Byte6, Byte7, Byte8, Byte9, Byte10, Byte11, Byte12, Byte13, Byte14, Byte15 };

    return vreinterpretq_s64_s8(vld1q_s8((const int8_t*)bytes));
#else
    return _mm_setr_epi8(Byte0, Byte1, Byte2, Byte3, Byte4, Byte5, Byte6, Byte7, Byte8, Byte9, Byte10, Byte11, Byte12, Byte13, Byte14, Byte15);
#endif
}

/**
 * Returns the high 16 bits of each unsigned 16-bit lane product.
 */
FORCEINLINE
PH_INT128
PhMultiplyHighUINT128by16(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    uint16x8_t a = vreinterpretq_u16_s64(A);
    uint16x8_t b = vreinterpretq_u16_s64(B);
    uint32x4_t low = vmull_u16(vget_low_u16(a), vget_low_u16(b));
    uint32x4_t high = vmull_u16(vget_high_u16(a), vget_high_u16(b));

    return vreinterpretq_s64_u16(vcombine_u16(vshrn_n_u32(low, 16), vshrn_n_u32(high, 16)));
#else
    return _mm_mulhi_epu16(A, B);
#endif
}

/**
 * Returns the low 16 bits of each 16-bit lane product.
 */
FORCEINLINE
PH_INT128
PhMultiplyLowINT128by16(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s16(vmulq_s16(vreinterpretq_s16_s64(A), vreinterpretq_s16_s64(B)));
#else
    return _mm_mullo_epi16(A, B);
#endif
}

/**
 * Compares signed byte lanes, returning 0xFF for A > B and zero otherwise.
 */
FORCEINLINE
PH_INT128
PhCompareGtINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vcgtq_s8(vreinterpretq_s8_s64(A), vreinterpretq_s8_s64(B)));
#else
    return _mm_cmpgt_epi8(A, B);
#endif
}

/**
 * Subtracts unsigned byte lanes, saturating each result at zero.
 */
FORCEINLINE
PH_INT128
PhSubSaturateUINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vqsubq_u8(vreinterpretq_u8_s64(A), vreinterpretq_u8_s64(B)));
#else
    return _mm_subs_epu8(A, B);
#endif
}

/**
 * Subtracts byte lanes with wrapping arithmetic.
 */
FORCEINLINE
PH_INT128
PhSubINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s8(vsubq_s8(vreinterpretq_s8_s64(A), vreinterpretq_s8_s64(B)));
#else
    return _mm_sub_epi8(A, B);
#endif
}

/**
 * Adds byte lanes with wrapping arithmetic.
 */
FORCEINLINE
PH_INT128
PhAddINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s8(vaddq_s8(vreinterpretq_s8_s64(A), vreinterpretq_s8_s64(B)));
#else
    return _mm_add_epi8(A, B);
#endif
}

/**
 * Broadcasts a 16-bit signed integer into all 16-bit lanes of a 128-bit vector.
 *
 * \param[in] Value 16-bit value to broadcast.
 * \return A PH_INT128 with Value replicated in each 16-bit lane.
 */
FORCEINLINE
PH_INT128
PhSetINT128by16(
    _In_ SHORT Value
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s16(vdupq_n_s16(Value));
#else
    return _mm_set1_epi16(Value);
#endif
}

/**
 * Broadcasts a 32-bit signed integer into all 32-bit lanes of a 128-bit vector.
 *
 * \param[in] Value 32-bit value to broadcast.
 * \return A PH_INT128 with Value replicated in each 32-bit lane.
 */
FORCEINLINE
PH_INT128
PhSetINT128by32(
    _In_ LONG Value
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s32(vdupq_n_s32(Value));
#else
    return _mm_set1_epi32(Value);
#endif
}

/**
 * Broadcasts a 32-bit unsigned integer into all 32-bit lanes of a 128-bit vector.
 *
 * \param[in] Value 32-bit unsigned value to broadcast.
 * \return A PH_INT128 with Value replicated in each 32-bit lane.
 */
FORCEINLINE
PH_INT128
PhSetUINT128by32(
    _In_ ULONG Value
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u32(vdupq_n_u32(Value));
#else
    return _mm_set1_epi32(Value);
#endif
}

/**
 * Broadcasts a single float by loading it as a replicated scalar into a 128-bit vector.
 *
 * \param[in] Value Float value to replicate.
 * \return A PH_FLOAT128 with Value in every lane.
 */
FORCEINLINE
PH_FLOAT128
PhSetFLOAT128by32(
    _In_ FLOAT Value
    )
{
#ifdef _ARM64_
    return vld1q_dup_f32(&Value);
#else
    return _mm_load_ps1(&Value);
#endif
}

/**
 * Loads four floats from memory into a 128-bit float vector.
 *
 * \param[in] Memory Pointer to 4 floats (must be readable).
 * \return A PH_FLOAT128 loaded from Memory.
 */
FORCEINLINE
PH_FLOAT128
PhLoadFLOAT128(
    _In_reads_(4) PFLOAT Memory
    )
{
#ifdef _ARM64_
    return vld1q_f32(Memory);
#else
    return _mm_load_ps(Memory);
#endif
}

/**
 * Loads four floats from an unaligned memory address into a 128-bit float vector.
 *
 * \param[in] Memory Pointer to 4 floats (does not need to be aligned).
 * \return A PH_FLOAT128 loaded from Memory.
 */
FORCEINLINE
PH_FLOAT128
PhLoadFLOAT128U(
    _In_reads_(4) const FLOAT* Memory
    )
{
#ifdef _ARM64_
    return vld1q_f32(Memory);
#else
    return _mm_loadu_ps(Memory);
#endif
}

/**
 * Adds two 128-bit float vectors lane-wise.
 *
 * \param[in] A First addend vector.
 * \param[in] B Second addend vector.
 * \return The lane-wise sum vector.
 */
FORCEINLINE
PH_FLOAT128
PhAddFLOAT128(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    return vaddq_f32(A, B);
#else
    return _mm_add_ps(A, B);
#endif
}

/**
 * Divides one 128-bit floating-point vector by another.
 *
 * \param Divisor The divisor vector used to divide the Dividend.
 * \param Dividend The dividend vector to be divided.
 * \return A PH_FLOAT128 containing the lane-wise results of the division.
 */
FORCEINLINE
PH_FLOAT128
PhDivideFLOAT128(
    _In_ PH_FLOAT128 Divisor,
    _In_ PH_FLOAT128 Dividend
    )
{
#ifdef _ARM64_
    // AArch64 has a native IEEE divide, so results match _mm_div_ps exactly
    // (the reciprocal-estimate form is only needed on ARMv7).
    return vdivq_f32(Divisor, Dividend);
#else
    return _mm_div_ps(Divisor, Dividend);
#endif
}

/**
 * Returns the lane-wise maximum of two 128-bit float vectors.
 *
 * \param[in] A First vector.
 * \param[in] B Second vector.
 * \return A vector containing the maximum of A and B per lane.
 */
FORCEINLINE
PH_FLOAT128
PhMaxFLOAT128(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    // Matches _mm_max_ps: B is returned when either lane is NaN (vmaxq_f32 returns NaN).
    return vbslq_f32(vcgtq_f32(A, B), A, B);
#else
    return _mm_max_ps(A, B);
#endif
}

/**
 * Multiplies two 128-bit float vectors lane-wise.
 *
 * \param[in] A First multiplicand vector.
 * \param[in] B Second multiplicand vector.
 * \return The lane-wise product vector.
 */
FORCEINLINE
PH_FLOAT128
PhMultiplyFLOAT128(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    return vmulq_f32(A, B);
#else
    return _mm_mul_ps(A, B);
#endif
}

/**
 * Stores four floats from a 128-bit vector to memory.
 *
 * \param[out] Target Destination pointer to 4 floats (writable).
 * \param[in] Value Vector to store.
 */
FORCEINLINE
VOID
PhStoreFLOAT128(
    _Out_writes_(4) PFLOAT Target,
    _In_ PH_FLOAT128 Value
    )
{
#ifdef _ARM64_
    vst1q_f32(Target, Value);
#else
    _mm_store_ps(Target, Value);
#endif
}

/**
 * Stores four floats from a 128-bit vector to an unaligned memory address.
 *
 * \param[out] Target Destination pointer to 4 floats (does not need to be aligned).
 * \param[in] Value Vector to store.
 */
FORCEINLINE
VOID
PhStoreFLOAT128U(
    _Out_writes_(4) PFLOAT Target,
    _In_ PH_FLOAT128 Value
    )
{
#ifdef _ARM64_
    vst1q_f32(Target, Value);
#else
    _mm_storeu_ps(Target, Value);
#endif
}

/**
 * Stores the lowest single float lane of a 128-bit vector to memory.
 *
 * \param[out] Target Destination pointer to a float.
 * \param[in] Value Vector containing the value to store in lane 0.
 */
FORCEINLINE
VOID
PhStoreFLOAT128LowSingle(
    _Out_writes_(1) PFLOAT Target,
    _In_ PH_FLOAT128 Value
    )
{
#ifdef _ARM64_
    vst1q_lane_f32(Target, Value, 0);
#else
    _mm_store_ss(Target, Value);
#endif
}

/**
 * Returns a 128-bit float vector set to zero.
 *
 * \return A PH_FLOAT128 with all lanes set to 0.0f.
 */
FORCEINLINE
PH_FLOAT128
PhZeroFLOAT128(
    VOID
    )
{
#ifdef _ARM64_
    return vdupq_n_f32(0);
#else
    return _mm_setzero_ps();
#endif
}

#ifndef _MM_SHUFFLE
#define _MM_SHUFFLE(fp3,fp2,fp1,fp0) (((fp3) << 6) | ((fp2) << 4) | ((fp1) << 2) | ((fp0)))
#endif

/**
 * Shuffle/combine lanes from two 128-bit float vectors in the 2,1,0,3 order.
 *
 * \param[in] A First input vector.
 * \param[in] B Second input vector.
 * \return A shuffled PH_FLOAT128 composed of selected lanes from A and B.
 */
FORCEINLINE
PH_FLOAT128
PhShuffleFLOAT128_2103(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    // https://github.com/DLTcollab/sse2neon/blob/master/sse2neon.h
    float32x2_t a03 = vget_low_f32(vextq_f32(A, A, 3));
    float32x2_t b21 = vget_high_f32(vextq_f32(B, B, 3));
    return vcombine_f32(a03, b21);
#else
    return _mm_shuffle_ps(A, B, _MM_SHUFFLE(2, 1, 0, 3));
#endif
}

/**
 * Shuffle/combine lanes from two 128-bit float vectors in the 2,3,0,1 order.
 *
 * \param[in] A First input vector.
 * \param[in] B Second input vector.
 * \return A shuffled PH_FLOAT128 composed of selected lanes from A and B.
 */
FORCEINLINE
PH_FLOAT128
PhShuffleFLOAT128_2301(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    // [A1, A0, B3, B2] to match _MM_SHUFFLE(2, 3, 0, 1)
    float32x2_t a10 = vrev64_f32(vget_low_f32(A));
    float32x2_t b32 = vrev64_f32(vget_high_f32(B));
    return vcombine_f32(a10, b32);
#else
    return _mm_shuffle_ps(A, B, _MM_SHUFFLE(2, 3, 0, 1));
#endif
}

/**
 * Shuffle/combine lanes from two 128-bit float vectors in the 1,0,3,2 order.
 *
 * \param[in] A First input vector.
 * \param[in] B Second input vector.
 * \return A shuffled PH_FLOAT128 composed of selected lanes from A and B.
 */
FORCEINLINE
PH_FLOAT128
PhShuffleFLOAT128_1032(
    _In_ PH_FLOAT128 A,
    _In_ PH_FLOAT128 B
    )
{
#ifdef _ARM64_
    // [A2, A3, B0, B1] to match _MM_SHUFFLE(1, 0, 3, 2)
    float32x2_t a23 = vget_high_f32(A);
    float32x2_t b01 = vget_low_f32(B);
    return vcombine_f32(a23, b01);
#else
    return _mm_shuffle_ps(A, B, _MM_SHUFFLE(1, 0, 3, 2));
#endif
}
/**
 * Shift each 32-bit lane left by a constant count.
 *
 * \param[in] A Vector to shift.
 * \param[in] Count Shift count in bits (0-255).
 * \return The shifted vector.
 */
FORCEINLINE
PH_INT128
PhShiftLeftINT128(
    _In_ PH_INT128 A,
    _In_ _In_range_(0, 255) INT32 Count
    )
{
#ifdef _ARM64_
    // vshlq uses the signed low byte of the count, so clamp to match
    // _mm_slli_epi32, which zeroes the lanes for any count above 31.
    if (Count > 31)
        return PhSetZeroINT128();

    return vreinterpretq_s64_s32(vshlq_s32(vreinterpretq_s32_s64(A), vdupq_n_s32(Count)));
#else
    return _mm_slli_epi32(A, Count);
#endif
}

/**
 * Shift each 32-bit lane right logically by a constant count.
 *
 * \param[in] A Vector to shift.
 * \param[in] Count Shift count in bits (0-255).
 * \return The shifted vector.
 */
FORCEINLINE
PH_INT128
PhShiftRightINT128(
    _In_ PH_INT128 A,
    _In_ _In_range_(0, 255) INT32 Count
    )
{
#ifdef _ARM64_
    if (Count > 31)
        return PhSetZeroINT128();

    return vreinterpretq_s64_u32(vshlq_u32(vreinterpretq_u32_s64(A), vdupq_n_s32(-Count)));
#else
    return _mm_srli_epi32(A, Count);
#endif
}

/**
 * Compares two 128-bit integer vectors lane-wise treating lanes as signed 16-bit values.
 *
 * \param[in] A Left operand.
 * \param[in] B Right operand.
 * \return A mask vector with 0xFFFF in lanes where A > B, otherwise 0.
 */
FORCEINLINE
PH_INT128
PhCompareGtINT128by16(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u16(vcgtq_s16(vreinterpretq_s16_s64(A), vreinterpretq_s16_s64(B)));
#else
    return _mm_cmpgt_epi16(A, B);
#endif
}

/**
 * Adds two 128-bit integer vectors lane-wise using 16-bit signed lanes.
 *
 * \param[in] A First addend.
 * \param[in] B Second addend.
 * \return Lane-wise sum vector.
 */
FORCEINLINE
PH_INT128
PhAddINT128by16(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s16(vaddq_s16(vreinterpretq_s16_s64(A), vreinterpretq_s16_s64(B)));
#else
    return _mm_add_epi16(A, B);
#endif
}

/**
 * Adds two 128-bit integer vectors lane-wise using 32-bit lanes.
 *
 * \param[in] A First addend.
 * \param[in] B Second addend.
 * \return Lane-wise sum vector.
 */
FORCEINLINE
PH_INT128
PhAddINT128by32(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s32(vaddq_s32(vreinterpretq_s32_s64(A), vreinterpretq_s32_s64(B)));
#else
    return _mm_add_epi32(A, B);
#endif
}

/**
 * Subtracts two 128-bit integer vectors lane-wise using 16-bit signed lanes.
 *
 * \param[in] A Minuend.
 * \param[in] B Subtrahend.
 * \return Lane-wise difference vector.
 */
FORCEINLINE
PH_INT128
PhSubINT128by16(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_s16(vsubq_s16(vreinterpretq_s16_s64(A), vreinterpretq_s16_s64(B)));
#else
    return _mm_sub_epi16(A, B);
#endif
}

/**
 * Bitwise AND of two 128-bit integer vectors.
 *
 * \param[in] A First operand.
 * \param[in] B Second operand.
 * \return Result of A & B.
 */
FORCEINLINE
PH_INT128
PhAndINT128(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vandq_s64(A, B);
#else
    return _mm_and_si128(A, B);
#endif
}

/**
 * Bitwise ANDNOT of two 128-bit integer vectors.
 * Computes (~A) & B.
 *
 * \param[in] A First operand (inverted).
 * \param[in] B Second operand.
 * \return Result of (~A) & B.
 */
FORCEINLINE
PH_INT128
PhAndNotINT128(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vbicq_s64(B, A);
#else
    return _mm_andnot_si128(A, B);
#endif
}

/**
 * Bitwise OR of two 128-bit integer vectors.
 *
 * \param[in] A First operand.
 * \param[in] B Second operand.
 * \return Result of A | B.
 */
FORCEINLINE
PH_INT128
PhOrINT128(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vorrq_s64(A, B);
#else
    return _mm_or_si128(A, B);
#endif
}

/**
 * Byte-shuffle a 128-bit vector using per-byte indices (pshufb / tbl).
 *
 * \param[in] Value Source bytes to gather from.
 * \param[in] Indices Per-byte source index in the low four bits.
 * \return A vector whose byte i is Value[Indices[i] & 0x0f], or zero when
 * the high bit of Indices[i] is set.
 */
FORCEINLINE
PH_INT128
PhShuffleINT128by8(
    _In_ PH_INT128 Value,
    _In_ PH_INT128 Indices
    )
{
#ifdef _ARM64_
    uint8x16_t indices = vandq_u8(vreinterpretq_u8_s64(Indices), vdupq_n_u8(0x8f));
    return vreinterpretq_s64_u8(vqtbl1q_u8(vreinterpretq_u8_s64(Value), indices));
#else
    return _mm_shuffle_epi8(Value, Indices);
#endif
}

/**
 * Multiply unsigned bytes from Left by signed bytes from Right and add
 * adjacent products with signed 16-bit saturation.
 */
FORCEINLINE
PH_INT128
PhMultiplyAddSaturateUINT128by8(
    _In_ PH_INT128 Left,
    _In_ PH_INT128 Right
    )
{
#ifdef _ARM64_
    uint8x16_t leftBytes = vreinterpretq_u8_s64(Left);
    int8x16_t rightBytes = vreinterpretq_s8_s64(Right);
    int16x8_t lowProducts = vmulq_s16(
        vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(leftBytes))),
        vmovl_s8(vget_low_s8(rightBytes))
        );
    int16x8_t highProducts = vmulq_s16(
        vreinterpretq_s16_u16(vmovl_u8(vget_high_u8(leftBytes))),
        vmovl_s8(vget_high_s8(rightBytes))
        );

    return vreinterpretq_s64_s16(vcombine_s16(
        vqmovn_s32(vpaddlq_s16(lowProducts)),
        vqmovn_s32(vpaddlq_s16(highProducts))
        ));
#else
    return _mm_maddubs_epi16(Left, Right);
#endif
}

/**
 * Logically shift each 16-bit lane right by 4 bits.
 *
 * \param[in] Value Source vector.
 * \return A vector with every 16-bit lane shifted right (zero-fill) by 4.
 * \remarks Used by the nibble-extraction step of hex conversion, where the
 * result is immediately masked to a per-byte nibble.
 */
FORCEINLINE
PH_INT128
PhShiftRight4INT128by16(
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u16(vshrq_n_u16(vreinterpretq_u16_s64(Value), 4));
#else
    return _mm_srli_epi16(Value, 4);
#endif
}

/**
 * Interleave the low 8 bytes of two vectors (unpacklo / zip1).
 *
 * \param[in] A Source whose bytes occupy even output positions.
 * \param[in] B Source whose bytes occupy odd output positions.
 * \return [A0,B0,A1,B1,...,A7,B7].
 */
FORCEINLINE
PH_INT128
PhUnpackLowINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vzip1q_u8(vreinterpretq_u8_s64(A), vreinterpretq_u8_s64(B)));
#else
    return _mm_unpacklo_epi8(A, B);
#endif
}

/**
 * Interleave the high 8 bytes of two vectors (unpackhi / zip2).
 *
 * \param[in] A Source whose bytes occupy even output positions.
 * \param[in] B Source whose bytes occupy odd output positions.
 * \return [A8,B8,A9,B9,...,A15,B15].
 */
FORCEINLINE
PH_INT128
PhUnpackHighINT128by8(
    _In_ PH_INT128 A,
    _In_ PH_INT128 B
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vzip2q_u8(vreinterpretq_u8_s64(A), vreinterpretq_u8_s64(B)));
#else
    return _mm_unpackhi_epi8(A, B);
#endif
}

/**
 * Truncates sixteen unsigned words to their low bytes, preserving lane order.
 *
 * \param Low The first eight words.
 * \param High The last eight words.
 * \return Sixteen bytes containing the low byte of each input word.
 */
FORCEINLINE
PH_INT128
PhTruncateINT128by16To8(
    _In_ PH_INT128 Low,
    _In_ PH_INT128 High
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u8(vcombine_u8(
        vmovn_u16(vreinterpretq_u16_s64(Low)),
        vmovn_u16(vreinterpretq_u16_s64(High))));
#else
    const __m128i mask = _mm_set1_epi16(SHORT_C(0xff));
    return _mm_packus_epi16(_mm_and_si128(Low, mask), _mm_and_si128(High, mask));
#endif
}

/**
 * Horizontal sum of all sixteen unsigned bytes in a 128-bit vector.
 *
 * \param[in] Value Vector of 16 unsigned bytes.
 * \return The sum of the 16 byte lanes (0..16*255).
 */
FORCEINLINE
ULONG64
PhSumBytesINT128(
    _In_ PH_INT128 Value
    )
{
#ifdef _ARM64_
    return vaddlvq_u8(vreinterpretq_u8_s64(Value));
#else
    // _mm_sad_epu8 against zero yields two 64-bit partial sums (bytes 0..7 and
    // 8..15); add the lanes. Store-based extraction keeps this valid on 32-bit
    // x86 where _mm_cvtsi128_si64 is unavailable.
    ULONG64 partial[2];
    _mm_storeu_si128((__m128i*)partial, _mm_sad_epu8(Value, _mm_setzero_si128()));
    return partial[0] + partial[1];
#endif
}

/**
 * Convert 128-bit float vector to unsigned 32-bit integers per lane.
 *
 * \param[in] A Float vector to convert.
 * \return A PH_INT128 containing values rounded in the current rounding mode.
 * NaN and rounded values outside the unsigned 32-bit range yield UINT32_MAX.
 */
FORCEINLINE
PH_INT128
PhConvertFLOAT128ToUINT128(
    _In_ PH_FLOAT128 A
    )
{
#ifdef _ARM64_
    float32x4_t rounded = vrndiq_f32(A);
    uint32x4_t valid = vandq_u32(
        vcgeq_f32(rounded, vdupq_n_f32(0.0f)),
        vcltq_f32(rounded, vdupq_n_f32(0x1.0p32f))
        );
    return vreinterpretq_s64_u32(vorrq_u32(vcvtq_u32_f32(rounded), vmvnq_u32(valid)));
#else
    return _mm_cvtps_epu32(A);
#endif
}

/**
 * Convert 128-bit float vector to unsigned 32-bit integers, truncating toward zero
 * like a C cast (for values in range).
 *
 * \param[in] A Float vector to convert.
 * \return A PH_INT128 containing the truncated unsigned integers.
 * \remarks x86 requires AVX-512F and AVX-512VL.
 */
FORCEINLINE
PH_INT128
PhConvertFLOAT128ToUINT128Truncate(
    _In_ PH_FLOAT128 A
    )
{
#ifdef _ARM64_
    return vreinterpretq_s64_u32(vcvtq_u32_f32(A));
#else
    return _mm_cvttps_epu32(A);
#endif
}

/**
 * Convert 128-bit signed 32-bit integer vector to float per lane.
 *
 * \param[in] A Integer vector to convert.
 * \return A PH_FLOAT128 containing converted floats.
 */
FORCEINLINE
PH_FLOAT128
PhConvertINT128ToFLOAT128(
    _In_ PH_INT128 A
    )
{
#ifdef _ARM64_
    return vcvtq_f32_s32(vreinterpretq_s32_s64(A));
#else
    return _mm_cvtepi32_ps(A);
#endif
}

/**
 * Convert ASCII lower-case letters (a-z) to upper-case (A-Z) for 16-bit lanes.
 *
 * \param[in] Input Vector containing UTF-16 characters in 16-bit lanes.
 * \return Vector with ASCII letters converted to upper-case; other values unchanged.
 */
FORCEINLINE
PH_INT128
PhUppercaseLatin1INT128by16(
    _In_ PH_INT128 Input
    )
{
#ifdef _ARM64_
    // NEON: convert a-z (0x61-0x7A) and -> (0xE0-0xFE) excluding (0xF7)
    uint16x8_t input = vreinterpretq_u16_s64(Input);
    uint16x8_t ge_a = vcgeq_u16(input, vdupq_n_u16(0x0061));
    uint16x8_t le_z = vcleq_u16(input, vdupq_n_u16(0x007A));
    uint16x8_t mask1 = vandq_u16(ge_a, le_z);
    uint16x8_t ge_lat = vcgeq_u16(input, vdupq_n_u16(0x00E0));
    uint16x8_t le_lat = vcleq_u16(input, vdupq_n_u16(0x00FE));
    uint16x8_t mask2 = vandq_u16(ge_lat, le_lat);
    uint16x8_t not_div = vceqq_u16(input, vdupq_n_u16(0x00F7));
    mask2 = vbicq_u16(mask2, not_div);
    uint16x8_t final_mask = vorrq_u16(mask1, mask2);
    return vreinterpretq_s64_u16(vsubq_u16(input, vandq_u16(final_mask, vdupq_n_u16(0x0020))));
#else
    // SSE2: convert a-z (0x61-0x7A) and -> (0xE0-0xFE) excluding (0xF7)
    __m128i ge_a = _mm_cmpgt_epi16(Input, _mm_set1_epi16(SHORT_C(0x0060)));
    __m128i le_z = _mm_cmpgt_epi16(_mm_set1_epi16(SHORT_C(0x007B)), Input);
    __m128i mask1 = _mm_and_si128(ge_a, le_z);
    __m128i ge_lat = _mm_cmpgt_epi16(Input, _mm_set1_epi16(SHORT_C(0x00DF)));
    __m128i le_lat = _mm_cmpgt_epi16(_mm_set1_epi16(SHORT_C(0x00FF)), Input);
    __m128i mask2 = _mm_and_si128(ge_lat, le_lat);
    __m128i is_div = _mm_cmpeq_epi16(Input, _mm_set1_epi16(SHORT_C(0x00F7)));
    mask2 = _mm_andnot_si128(is_div, mask2);
    __m128i final_mask = _mm_or_si128(mask1, mask2);
    return _mm_sub_epi16(Input, _mm_and_si128(final_mask, _mm_set1_epi16(SHORT_C(0x0020))));
#endif
}

#ifndef _ARM64_
/**
 * Convert Latin-1 lowercase letters to upper-case (AVX2).
 *
 * \param[in] Input 256-bit vector containing UTF-16 characters in 16-bit lanes.
 * \return Vector with letters converted to upper-case; other values unchanged.
 */
FORCEINLINE
__m256i
PhUppercaseLatin1INT256by16(
    _In_ __m256i Input
    )
{
    // convert a-z (0x61-0x7A) and -> (0xE0-0xFE) excluding (0xF7)
    __m256i ge_a = _mm256_cmpgt_epi16(Input, _mm256_set1_epi16(0x0060));
    __m256i le_z = _mm256_cmpgt_epi16(_mm256_set1_epi16(0x007B), Input);
    __m256i mask1 = _mm256_and_si256(ge_a, le_z);
    __m256i ge_lat = _mm256_cmpgt_epi16(Input, _mm256_set1_epi16(0x00DF));
    __m256i le_lat = _mm256_cmpgt_epi16(_mm256_set1_epi16(0x00FF), Input);
    __m256i mask2 = _mm256_and_si256(ge_lat, le_lat);
    __m256i is_div = _mm256_cmpeq_epi16(Input, _mm256_set1_epi16(0x00F7));
    mask2 = _mm256_andnot_si256(is_div, mask2);
    __m256i final_mask = _mm256_or_si256(mask1, mask2);
    return _mm256_sub_epi16(Input, _mm256_and_si256(final_mask, _mm256_set1_epi16(0x0020)));
}

#ifdef _WIN64
/**
 * Convert Latin-1 lowercase letters to upper-case (AVX-512).
 *
 * \param[in] Input 512-bit vector containing UTF-16 characters in 16-bit lanes.
 * \return Vector with letters converted to upper-case; other values unchanged.
 *
 * \remarks Uses mask registers and an unsigned range test rather than the pair
 * of signed comparisons the AVX2 form needs, so the result is identical while
 * the operation count is lower.
 */
FORCEINLINE
__m512i
PhUppercaseLatin1INT512by16(
    _In_ __m512i Input
    )
{
    // convert a-z (0x61-0x7A) and a-thorn (0xE0-0xFE) excluding division (0xF7)
    __mmask32 isAsciiLower;
    __mmask32 isLatinLower;
    __mmask32 isDivision;
    __mmask32 convert;

    isAsciiLower = _mm512_cmple_epu16_mask(
        _mm512_sub_epi16(Input, _mm512_set1_epi16(0x0061)),
        _mm512_set1_epi16(0x0019)
        );
    isLatinLower = _mm512_cmple_epu16_mask(
        _mm512_sub_epi16(Input, _mm512_set1_epi16(0x00E0)),
        _mm512_set1_epi16(0x001E)
        );
    isDivision = _mm512_cmpeq_epi16_mask(Input, _mm512_set1_epi16(0x00F7));

    convert = _kor_mask32(isAsciiLower, _kandn_mask32(isDivision, isLatinLower));

    return _mm512_mask_sub_epi16(Input, convert, Input, _mm512_set1_epi16(0x0020));
}
#endif
#endif

/**
 * Convert Latin-1 uppercase letters to lower-case for 16-bit lanes.
 *
 * \param[in] Input Vector containing UTF-16 characters in 16-bit lanes.
 * \return Vector with Latin-1 uppercase letters converted to lower-case; other values unchanged.
 */
FORCEINLINE
PH_INT128
PhLowercaseLatin1INT128by16(
    _In_ PH_INT128 Input
    )
{
#ifdef _ARM64_
    // NEON: convert A-Z (0x41-0x5A) and À-Þ (0xC0-0xDE) excluding × (0xD7)
    uint16x8_t input = vreinterpretq_u16_s64(Input);
    uint16x8_t ge_a = vcgeq_u16(input, vdupq_n_u16(0x0041));
    uint16x8_t le_z = vcleq_u16(input, vdupq_n_u16(0x005A));
    uint16x8_t mask1 = vandq_u16(ge_a, le_z);
    uint16x8_t ge_lat = vcgeq_u16(input, vdupq_n_u16(0x00C0));
    uint16x8_t le_lat = vcleq_u16(input, vdupq_n_u16(0x00DE));
    uint16x8_t mask2 = vandq_u16(ge_lat, le_lat);
    uint16x8_t is_mul = vceqq_u16(input, vdupq_n_u16(0x00D7));
    mask2 = vbicq_u16(mask2, is_mul);
    uint16x8_t final_mask = vorrq_u16(mask1, mask2);
    return vreinterpretq_s64_u16(vaddq_u16(input, vandq_u16(final_mask, vdupq_n_u16(0x0020))));
#else
    // SSE2: convert A-Z (0x41-0x5A) and À-Þ (0xC0-0xDE) excluding × (0xD7)
    __m128i ge_a = _mm_cmpgt_epi16(Input, _mm_set1_epi16(SHORT_C(0x0040)));
    __m128i le_z = _mm_cmpgt_epi16(_mm_set1_epi16(SHORT_C(0x005B)), Input);
    __m128i mask1 = _mm_and_si128(ge_a, le_z);
    __m128i ge_lat = _mm_cmpgt_epi16(Input, _mm_set1_epi16(SHORT_C(0x00BF)));
    __m128i le_lat = _mm_cmpgt_epi16(_mm_set1_epi16(SHORT_C(0x00DF)), Input);
    __m128i mask2 = _mm_and_si128(ge_lat, le_lat);
    __m128i is_mul = _mm_cmpeq_epi16(Input, _mm_set1_epi16(SHORT_C(0x00D7)));
    mask2 = _mm_andnot_si128(is_mul, mask2);
    __m128i final_mask = _mm_or_si128(mask1, mask2);
    return _mm_add_epi16(Input, _mm_and_si128(final_mask, _mm_set1_epi16(SHORT_C(0x0020))));
#endif
}

#ifndef _ARM64_
/**
 * Convert Latin-1 uppercase letters to lower-case (AVX2).
 */
FORCEINLINE
__m256i
PhLowercaseLatin1INT256by16(
    _In_ __m256i Input
    )
{
    __m256i ge_a = _mm256_cmpgt_epi16(Input, _mm256_set1_epi16(0x0040));
    __m256i le_z = _mm256_cmpgt_epi16(_mm256_set1_epi16(0x005B), Input);
    __m256i mask1 = _mm256_and_si256(ge_a, le_z);
    __m256i ge_lat = _mm256_cmpgt_epi16(Input, _mm256_set1_epi16(0x00BF));
    __m256i le_lat = _mm256_cmpgt_epi16(_mm256_set1_epi16(0x00DF), Input);
    __m256i mask2 = _mm256_and_si256(ge_lat, le_lat);
    __m256i is_mul = _mm256_cmpeq_epi16(Input, _mm256_set1_epi16(0x00D7));
    mask2 = _mm256_andnot_si256(is_mul, mask2);
    __m256i final_mask = _mm256_or_si256(mask1, mask2);
    return _mm256_add_epi16(Input, _mm256_and_si256(final_mask, _mm256_set1_epi16(0x0020)));
}

#ifdef _WIN64
/**
 * Convert Latin-1 uppercase letters to lower-case (AVX-512).
 */
FORCEINLINE
__m512i
PhLowercaseLatin1INT512by16(
    _In_ __m512i Input
    )
{
    __mmask32 isAsciiUpper;
    __mmask32 isLatinUpper;
    __mmask32 isMultiply;
    __mmask32 convert;

    isAsciiUpper = _mm512_cmple_epu16_mask(
        _mm512_sub_epi16(Input, _mm512_set1_epi16(0x0041)),
        _mm512_set1_epi16(0x0019)
        );
    isLatinUpper = _mm512_cmple_epu16_mask(
        _mm512_sub_epi16(Input, _mm512_set1_epi16(0x00C0)),
        _mm512_set1_epi16(0x001E)
        );
    isMultiply = _mm512_cmpeq_epi16_mask(Input, _mm512_set1_epi16(0x00D7));

    convert = _kor_mask32(isAsciiUpper, _kandn_mask32(isMultiply, isLatinUpper));

    return _mm512_mask_add_epi16(Input, convert, Input, _mm512_set1_epi16(0x0020));
}
#endif
#endif

FORCEINLINE
PH_INT128
PhUppercaseASCIIINT128by16(
    _In_ PH_INT128 Input
    )
{
#ifdef _ARM64_
    // NEON:  convert a-z to A-Z
    int16x8_t input = vreinterpretq_s16_s64(Input);
    uint16x8_t ge_a = vcgeq_s16(input, vdupq_n_s16(L'a'));
    uint16x8_t le_z = vcleq_s16(input, vdupq_n_s16(L'z'));
    int16x8_t mask = vreinterpretq_s16_u16(vandq_u16(ge_a, le_z));
    return vreinterpretq_s64_s16(vsubq_s16(input, vandq_s16(mask, vdupq_n_s16(0x20))));
#else
    // SSE2: convert a-z to A-Z (8 UTF-16 chars)
    __m128i ge_a = _mm_cmpgt_epi16(Input, _mm_set1_epi16(L'a' - 1));
    __m128i le_z = _mm_cmpgt_epi16(_mm_set1_epi16(L'z' + 1), Input);
    __m128i mask = _mm_and_si128(ge_a, le_z);
    return _mm_sub_epi16(Input, _mm_and_si128(mask, _mm_set1_epi16(SHORT_C(0x20))));
#endif
}

#ifndef _ARM64_
/**
 * Convert ASCII lower-case letters (a-z) to upper-case (A-Z) for 16-bit lanes (AVX2).
 *
 * \param[in] Input 256-bit vector containing UTF-16 characters in 16-bit lanes.
 * \return Vector with ASCII letters converted to upper-case; other values unchanged.
 */
FORCEINLINE
__m256i
PhUppercaseASCIIINT256by16(
    _In_ __m256i Input
    )
{
    __m256i ge_a = _mm256_cmpgt_epi16(Input, _mm256_set1_epi16(L'a' - 1));
    __m256i le_z = _mm256_cmpgt_epi16(_mm256_set1_epi16(L'z' + 1), Input);
    __m256i mask = _mm256_and_si256(ge_a, le_z);
    return _mm256_sub_epi16(Input, _mm256_and_si256(mask, _mm256_set1_epi16(0x20)));
}

/**
 * Convert 8 unsigned 32-bit integers in a 256-bit vector to floats.
 *
 * \param[in] Value 256-bit integer vector containing 8 uint32 values.
 * \return A __m256 of floats representing the unsigned conversion of Value.
 */
FORCEINLINE
__m256
_mm256_cvtf_epu32(
    _In_ __m256i Value
    )
{
    const __m256 mul = _mm256_set1_ps(0x1.0p16f);
    const __m256i hi = _mm256_srli_epi32(Value, 16);
    const __m256i lo = _mm256_srli_epi32(_mm256_slli_epi32(Value, 16), 16);
    const __m256 fHi = _mm256_mul_ps(_mm256_cvtepi32_ps(hi), mul);
    const __m256 fLo = _mm256_cvtepi32_ps(lo);

    return _mm256_add_ps(fHi, fLo);
}
#endif

/**
 * Convert a 128-bit vector of unsigned 32-bit integers to floats accurately.
 *
 * \param[in] Value Integer vector to convert.
 * \return Float vector with converted values.
 */
FORCEINLINE
PH_FLOAT128
PhConvertUINT128ToFLOAT128(
    _In_ PH_INT128 Value
    )
{
    // https://stackoverflow.com/questions/9151711/most-efficient-way-to-convert-vector-of-uint32-to-vector-of-float

    const PH_FLOAT128 mul = PhSetFLOAT128bySingle(0x1.0p16f); // 65536

    // Avoid double rounding by doing two exact conversions of high and low 16-bit segments.

    const PH_INT128 hi = PhShiftRightINT128(Value, 16);
    const PH_INT128 lo = PhShiftRightINT128(PhShiftLeftINT128(Value, 16), 16); // PhAndINT128(Value, PhSetINT128by32(0x0000FFFF));
    const PH_FLOAT128 fHi = PhMultiplyFLOAT128(PhConvertINT128ToFLOAT128(hi), mul);
    const PH_FLOAT128 fLo = PhConvertINT128ToFLOAT128(lo);

    return PhAddFLOAT128(fHi, fLo);
}

#endif
