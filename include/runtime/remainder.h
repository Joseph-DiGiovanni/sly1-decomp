// SPDX-License-Identifier: CC0-1.0
// The functions of remainder.c.
#ifndef REMAINDER_H
#define REMAINDER_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s64 RemainderSigned64(s64 numerator, s64 denominator) __asm__("__moddi3");
#ifdef __cplusplus
}
#endif

#endif
