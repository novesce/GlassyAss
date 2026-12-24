// SPDX-License-Identifier: GPL-3.0-only
// Bionic r29 supplies the ABI, API guards and declarations. GCC needs the
// plain C spelling of ioctl and does not parse these diagnostic annotations.
#pragma once
#if !defined(__GNUC__) || defined(__clang__) || !defined(__ANDROID__) || !defined(__LP64__)
#error "Expected GCC targeting 64-bit Android"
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
