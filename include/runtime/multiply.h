// SPDX-License-Identifier: CC0-1.0
// The functions of multiply.c.
#ifndef MULTIPLY_H
#define MULTIPLY_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s64 MultiplySigned64(s64 a, s64 b) __asm__("__muldi3");
#ifdef __cplusplus
}
#endif

#endif
