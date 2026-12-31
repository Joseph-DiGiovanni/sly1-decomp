// SPDX-License-Identifier: CC0-1.0
// The functions of strncpy.c.
#ifndef STRNCPY_H
#define STRNCPY_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
char* CopyStringBounded(char* dst, const char* src, u32 n);
#ifdef __cplusplus
}
#endif

#endif
