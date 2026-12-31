// SPDX-License-Identifier: CC0-1.0
// The functions of double_to_u64.c.
#ifndef DOUBLE_TO_U64_H
#define DOUBLE_TO_U64_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
u64 ConvertDoubleToU64(double a) __asm__("__fixunsdfdi");
#ifdef __cplusplus
}
#endif

#endif
