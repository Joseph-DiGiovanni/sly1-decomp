// SPDX-License-Identifier: CC0-1.0
// The functions and globals of launch_patch.cpp.
#ifndef LAUNCH_PATCH_H
#define LAUNCH_PATCH_H

#include "common.h"
#include "sdk/syscall_patch_slot.h"

s32 CopyWordsForLaunchPatch(s32* dst, const s32* src, u32 size);
s32 IsLaunchPatchNeeded(void);
void InstallLaunchPatch(void);

extern SyscallPatchSlot g_launchPatchCalls[];

#endif
