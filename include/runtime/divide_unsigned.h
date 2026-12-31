// SPDX-License-Identifier: CC0-1.0
// The functions of divide_unsigned.c.
#ifndef DIVIDE_UNSIGNED_H
#define DIVIDE_UNSIGNED_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
u64 DivideUnsigned64(u64 numerator, u64 denominator) __asm__("__udivdi3");
#ifdef __cplusplus
}
#endif

#endif
