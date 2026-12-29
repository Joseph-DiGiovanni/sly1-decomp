// SPDX-License-Identifier: CC0-1.0
// The functions of memory_compare.c.
#ifndef MEMORY_COMPARE_H
#define MEMORY_COMPARE_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s32 CompareMemory(const void* a, const void* b, u32 n);
#ifdef __cplusplus
}
#endif

#endif
