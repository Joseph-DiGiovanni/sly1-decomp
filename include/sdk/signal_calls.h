// SPDX-License-Identifier: CC0-1.0
// The functions and globals of signal_calls.c.
#ifndef SIGNAL_CALLS_H
#define SIGNAL_CALLS_H

#include "common.h"

struct LibraryState;

#ifdef __cplusplus
extern "C" {
#endif
s32 SendSignalFor(struct LibraryState* state, s32 processId, s32 signal);
s32 GetProcessIdFor(struct LibraryState* state);
extern s32 g_systemCallError;
#ifdef __cplusplus
}
#endif

#endif
