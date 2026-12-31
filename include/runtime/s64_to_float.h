// SPDX-License-Identifier: CC0-1.0
// The functions of s64_to_float.c.
#ifndef S64_TO_FLOAT_H
#define S64_TO_FLOAT_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
f32 ConvertS64ToFloat(s64 value) __asm__("__floatdisf");
#ifdef __cplusplus
}
#endif

#endif
