// SPDX-License-Identifier: CC0-1.0
// The functions of signal.c.
#ifndef SIGNAL_H
#define SIGNAL_H

#include "common.h"

struct LibraryState;

#ifdef __cplusplus
extern "C" {
#endif
s32 MakeSignalTable(struct LibraryState* state);
s32 RaiseSignalFor(struct LibraryState* state, s32 signal);
s32 RaiseSignal(s32 signal);
#ifdef __cplusplus
}
#endif

#endif
