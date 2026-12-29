// SPDX-License-Identifier: CC0-1.0
// The functions of entry.cpp.
#ifndef ENTRY_H
#define ENTRY_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
u8* SetUpMainThread(void);
void RunProgram(void);
void ExitProgram(s32 status);
void EndMainThread(void);
#ifdef __cplusplus
}
#endif

#endif
