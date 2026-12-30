// SPDX-License-Identifier: CC0-1.0
// The functions of remainder_unsigned.c.
#ifndef REMAINDER_UNSIGNED_H
#define REMAINDER_UNSIGNED_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
u64 RemainderUnsigned64(u64 numerator, u64 denominator) __asm__("__umoddi3");
#ifdef __cplusplus
}
#endif

#endif
