// SPDX-License-Identifier: CC0-1.0
// The functions of reduce_large_by_half_pi.c.
#ifndef REDUCE_LARGE_BY_HALF_PI_H
#define REDUCE_LARGE_BY_HALF_PI_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s32 ReduceLargeByHalfPi(f32* digits, f32* parts, s32 exponent, s32 digitCount, s32 precision, const s32* twoOverPi);
#ifdef __cplusplus
}
#endif

#endif
