// SPDX-License-Identifier: CC0-1.0
// The functions of memory_move.c.
#ifndef MEMORY_MOVE_H
#define MEMORY_MOVE_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void* MoveMemory(void* dst, const void* src, u32 n);
#ifdef __cplusplus
}
#endif

#endif
