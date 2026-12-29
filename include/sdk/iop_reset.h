// SPDX-License-Identifier: CC0-1.0
// The functions and globals of iop_reset.cpp.
#ifndef IOP_RESET_H
#define IOP_RESET_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s32 DisableInterrupts(void);
s32 EnableInterrupts(void);
void InitKernelLibrary();
#ifdef __cplusplus
}

s32 SendIopReset(char* commandLine, s32 option);
s32 IsIopResetDone(void);
s32 ResetIop(char* argument);
void CreateLibrarySemaphores(void);
s32* FindKernelWord(s32 value);
s32 FindSystemCallTable(void);
extern s32 g_librarySemaphore0;
extern s32 g_librarySemaphore1;
extern const char g_ttyPacketSizeText[];
extern const char g_ttyReceiveErrorText[];
extern const char g_ttySendErrorText[];
extern const char g_ttyWordLengthErrorText[];
#endif

#endif
