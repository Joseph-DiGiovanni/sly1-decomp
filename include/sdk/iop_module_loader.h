// SPDX-License-Identifier: CC0-1.0
// The functions and globals of iop_module_loader.cpp.
#ifndef IOP_MODULE_LOADER_H
#define IOP_MODULE_LOADER_H

#include "common.h"

s32 BindModuleLoader(void);
s32 IsModuleLoaderMismatched(void);
s32 ForgetModuleLoader(void);
s32 SendModuleLoadRequest(const char* name, s32 argsSize, const void* args, s32* outStartResult, s32 function);
s32 LoadIopModuleFile(const char* path, s32 argsSize, const void* args);
extern s32 g_moduleLoaderBound;
extern const char* g_moduleLoaderAnyVersion;
extern const char g_unusedModuleLoaderAllText[];

#endif
