// SPDX-License-Identifier: CC0-1.0
// The functions and globals of alarm_patch.cpp.
#ifndef ALARM_PATCH_H
#define ALARM_PATCH_H

#include "common.h"
#include "sdk/syscall_patch_slot.h"

s32 CopyWordsForAlarmPatch(s32* dst, const s32* src, u32 size);
void InstallAlarmPatch(void);

extern SyscallPatchSlot g_alarmPatchCalls[];

#endif
