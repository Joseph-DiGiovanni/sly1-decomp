// SPDX-License-Identifier: CC0-1.0
// The functions of soft_float.c.
#ifndef SOFT_FLOAT_H
#define SOFT_FLOAT_H

#include "common.h"

struct UnpackedDouble;

#ifdef __cplusplus
extern "C" {
#endif
u64 PackDouble(struct UnpackedDouble* parts);
void UnpackDouble(u64* in, struct UnpackedDouble* out);
struct UnpackedDouble* AddUnpackedDoubles(struct UnpackedDouble* a, struct UnpackedDouble* b,
                                          struct UnpackedDouble* result);
u64 AddDoubles(u64 aBits, u64 bBits) __asm__("dpadd");
u64 SubtractDoubles(u64 aBits, u64 bBits) __asm__("dpsub");
u64 MultiplyDoubles(u64 aBits, u64 bBits) __asm__("dpmul");
u64 DivideDoubles(u64 dividendBits, u64 divisorBits) __asm__("dpdiv");
s32 CompareUnpackedDoubles(struct UnpackedDouble* a, struct UnpackedDouble* b);
s32 CompareDoubles(u64 aBits, u64 bBits) __asm__("dpcmp");
u64 ConvertS32ToDouble(s32 value) __asm__("litodp");
s32 ConvertDoubleToS32(u64 value) __asm__("dptoli");
u32 ConvertDoubleToU32(u64 value) __asm__("dptoul");
u64 PackDoubleFromParts(s32 kind, s32 sign, s32 exponent, u64 fraction);
f32 ConvertDoubleToFloat(u64 bits) __asm__("dptofp");
#ifdef __cplusplus
}
#endif

#endif
