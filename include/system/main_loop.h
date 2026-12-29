// SPDX-License-Identifier: CC0-1.0
// The functions and globals of main_loop.cpp.
#ifndef MAIN_LOOP_H
#define MAIN_LOOP_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void RunMainLoop(s32 argumentCount, char** arguments);
#ifdef __cplusplus
}

void LoadIopModules();
void LoadVu0Microprograms(void);
void LoadVu1Microprograms();
void RunStartupInitializers(void);
extern const char* g_iopModuleNames[];
extern s32 g_mainArgumentCount;
extern char** g_mainArguments;
#endif

#endif
