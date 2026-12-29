// SPDX-License-Identifier: CC0-1.0
// The functions of error_hook.c.
#ifndef ERROR_HOOK_H
#define ERROR_HOOK_H

#include "common.h"

struct MathError;

#ifdef __cplusplus
extern "C" {
#endif
s32 HandleMathError(struct MathError* error);
#ifdef __cplusplus
}
#endif

#endif
