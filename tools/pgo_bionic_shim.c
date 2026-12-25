// SPDX-License-Identifier: GPL-3.0-only
// PGO-generate-only Bionic shim for glibc-built cross-GCC libgcov.a.
// Compiled and linked ONLY when GLASSYASS_PGO=generate (never in release or PGO-use APKs).
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

__attribute__((visibility("hidden")))
int *__errno_location(void) {
    return &errno;
}

__attribute__((visibility("hidden")))
long __isoc23_strtol(const char *nptr, char **endptr, int base) {
    return strtol(nptr, endptr, base);
}

__attribute__((visibility("hidden")))
uint32_t __aarch64_ldadd4_relax(uint32_t val, uint32_t *ptr) {
    return __atomic_fetch_add(ptr, val, __ATOMIC_RELAXED);
}

__attribute__((visibility("hidden")))
uint64_t __aarch64_ldadd8_relax(uint64_t val, uint64_t *ptr) {
    return __atomic_fetch_add(ptr, val, __ATOMIC_RELAXED);
}

__attribute__((visibility("hidden")))
uint64_t __aarch64_ldset8_relax(uint64_t val, uint64_t *ptr) {
    return __atomic_fetch_or(ptr, val, __ATOMIC_RELAXED);
}

__attribute__((visibility("hidden")))
uint32_t __aarch64_ldset4_relax(uint32_t val, uint32_t *ptr) {
    return __atomic_fetch_or(ptr, val, __ATOMIC_RELAXED);
}

__attribute__((visibility("hidden")))
uint64_t __aarch64_cas8_sync(uint64_t expected, uint64_t desired, uint64_t *ptr) {
    __atomic_compare_exchange_n(ptr, &expected, desired, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
