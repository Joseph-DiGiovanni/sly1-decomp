// SPDX-License-Identifier: CC0-1.0
// The functions and globals of tlb_patch.cpp.
#ifndef TLB_PATCH_H
#define TLB_PATCH_H

#include "common.h"
#include "sdk/syscall_patch_slot.h"

s32 CopyWordsForTlbPatch(s32* dst, const s32* src, u32 size);
void InstallTlbPatch();

extern SyscallPatchSlot g_tlbPatchCalls[];

#endif
