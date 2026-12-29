// SPDX-License-Identifier: CC0-1.0
// The functions of memory_copy.c.
#ifndef MEMORY_COPY_H
#define MEMORY_COPY_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void* CopyBytes(void* dst, const void* src, u32 n);
#ifdef __cplusplus
}
#endif

#endif
