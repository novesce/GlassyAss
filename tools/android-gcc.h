// SPDX-License-Identifier: GPL-3.0-only
// Bionic r29 supplies the ABI, API guards and declarations. GCC needs the
// plain C spelling of ioctl and does not parse these diagnostic annotations.
#pragma once
#if !defined(__GNUC__) || defined(__clang__) || !defined(__ANDROID__) || \
    defined(__STRICT_ANSI__) || !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#error "Expected GCC targeting Android in GNU23 mode (-std=gnu23)"
#endif
#if defined(__arm__)
#if !defined(__ARM_ARCH_7A__) || !defined(__ARMEL__) || !defined(__ARM_PCS) || \
    defined(__ARM_PCS_VFP) || defined(__ARM_NEON) || defined(__ARM_FEATURE_IDIV) || \
    __ARM_FP != 12 || __ARM_SIZEOF_MINIMAL_ENUM != 4 || __SIZEOF_POINTER__ != 4
#error "Expected ARMv7-A softfp, VFPv3-D16 and 32-bit enums"
#endif
#elif !defined(__LP64__) || !(defined(__aarch64__) || defined(__x86_64__))
#error "Unsupported Android ABI"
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
