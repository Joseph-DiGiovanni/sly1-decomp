// SPDX-License-Identifier: CC0-1.0
// The functions of s64_to_double.c.
#ifndef S64_TO_DOUBLE_H
#define S64_TO_DOUBLE_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
double ConvertS64ToDouble(s64 value) __asm__("__floatdidf");
#ifdef __cplusplus
}
#endif

#endif
