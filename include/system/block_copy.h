// SPDX-License-Identifier: CC0-1.0
// The functions of block_copy.cpp.
#ifndef BLOCK_COPY_H
#define BLOCK_COPY_H

#include "common.h"

void CopyQuadwords(void* dst, const void* src, s32 count);
void CopyMemory(void* dst, const void* src, u32 size);

#endif
