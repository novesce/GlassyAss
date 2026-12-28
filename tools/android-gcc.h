// SPDX-License-Identifier: GPL-3.0-only
// Bionic r29 supplies the ABI, API guards and declarations. GCC needs the
// plain C spelling of ioctl and does not parse these diagnostic annotations.
#pragma once
#if !defined(__GNUC__) || defined(__clang__) || !defined(__ANDROID__) || \
    defined(__STRICT_ANSI__) || !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#error "Expected GCC targeting Android in GNU23 mode (-std=gnu23)"
#endif
#if __STDC_VERSION__ < 202311L || __ANDROID_API__ != 26 || __ANDROID_MIN_SDK_VERSION__ != 26
#error "Expected GCC GNU23 with API 26 declarations"
#endif
#if defined(__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__)
#error "Probe newer APIs at runtime instead of using weak imports"
#endif
#if defined(__aarch64__) && (__ARM_ARCH != 8 || defined(__ARM_FEATURE_ATOMICS) || \
    defined(__ARM_FEATURE_DOTPROD) || defined(__ARM_FEATURE_SVE))
#error "Expected baseline ARMv8-A"
#endif
#if defined(__x86_64__) && (defined(__SSE3__) || defined(__AVX__) || defined(__POPCNT__))
#error "Expected baseline x86-64"
#endif
#if defined(__arm__)
#if !defined(__ARM_ARCH_7A__) || !defined(__ARMEL__) || !defined(__ARM_PCS) || \
    defined(__ARM_PCS_VFP) || defined(__ARM_NEON) || defined(__ARM_FEATURE_IDIV) || \
    __ARM_FP != 12 || __ARM_SIZEOF_MINIMAL_ENUM != 4 || __SIZEOF_POINTER__ != 4
#error "Expected ARMv7-A softfp, VFPv3-D16 and 32-bit enums"
#endif
#elif defined(__i386__)
#if !defined(__SSE2__) || !defined(__SSE2_MATH__) || defined(__SSE3__) || \
    __SIZEOF_LONG_DOUBLE__ != 8 || __SIZEOF_POINTER__ != 4 || defined(__AVX__)
#error "Expected Android x86 with SSE2 math and 64-bit long double"
#endif
#elif !defined(__LP64__) || !(defined(__aarch64__) || defined(__x86_64__))
#error "Unsupported Android ABI"
#endif
// Bionic's overloads require Clang pass_object_size and enable_if. Do
// not inherit distro GCC defaults. Keep the NDK API guards and RTLD flags
// (RTLD_NOW is zero on 32-bit Bionic).
#undef _FORTIFY_SOURCE
#ifndef __has_feature
#define __has_feature(feature) 0
#endif
#ifndef __has_builtin
#define __has_builtin(builtin) 0
#endif
#define BIONIC_IOCTL_NO_SIGNEDNESS_OVERLOAD 1
#define _Nonnull
#define _Nullable
#define _Null_unspecified
#include <android/versioning.h>
#undef __BIONIC_AVAILABILITY
#define __BIONIC_AVAILABILITY(...)
#include <sys/cdefs.h>
// In time.h a format attribute precedes an asm alias, which GCC rejects.
#undef __strftimelike
#define __strftimelike(index)
