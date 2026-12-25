// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#if !defined(__GNUC__) || defined(__clang__) || defined(__STRICT_ANSI__) || \
    (!defined(__cplusplus) && (!defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L))
#error "Expected GCC in GNU23 mode (-std=gnu23)"
#endif

// Type-generic single-evaluation GNU23 statement expressions using auto/typeof.
#define gnu_min(a, b) ({ auto _a = (a); auto _b = (b); _a < _b ? _a : _b; })
#define gnu_max(a, b) ({ auto _a = (a); auto _b = (b); _a > _b ? _a : _b; })
#define gnu_clamp(v, lo, hi) ({ \
    auto _v = (v); auto _lo = (lo); auto _hi = (hi); \
    _v < _lo ? _lo : _v > _hi ? _hi : _v; \
})
#define gnu_swap(a, b) ({ \
    auto _pa = &(a); auto _pb = &(b); \
    typeof(*_pa) _tmp = *_pa; *_pa = *_pb; *_pb = _tmp; \
})

#define gnu_likely(x) __builtin_expect(!!(x), 1)
#define gnu_unlikely(x) __builtin_expect(!!(x), 0)

#ifndef __cplusplus
#define gnu_countof(a) \
    (sizeof(a) / sizeof((a)[0]) + \
     0 * sizeof(int[__builtin_types_compatible_p(typeof(a), typeof(&(a)[0])) ? -1 : 1]))
#endif
