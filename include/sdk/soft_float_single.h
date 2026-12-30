// SPDX-License-Identifier: CC0-1.0
// The functions of soft_float_single.c.
#ifndef SOFT_FLOAT_SINGLE_H
#define SOFT_FLOAT_SINGLE_H

#include "common.h"

struct UnpackedFloat;

#ifdef __cplusplus
extern "C" {
#endif
f32 PackFloat(struct UnpackedFloat* parts);
void UnpackFloat(u32* in, struct UnpackedFloat* out);
u32 ConvertFloatToU32(f32 value) __asm__("fptoui");
f32 PackFloatFromParts(s32 kind, s32 sign, s32 exponent, s32 fraction);
u64 ConvertFloatToDouble(f32 x) __asm__("fptodp");
#ifdef __cplusplus
}
#endif

#endif
