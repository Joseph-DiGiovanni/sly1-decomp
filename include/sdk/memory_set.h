// SPDX-License-Identifier: CC0-1.0
// The functions of memory_set.c.
#ifndef MEMORY_SET_H
#define MEMORY_SET_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void* FillMemory(void* dst, s32 value, u32 n) __asm__("memset");
#ifdef __cplusplus
}
#endif

#endif
