// SPDX-License-Identifier: CC0-1.0
// The functions of slot_pool.cpp.
#ifndef SLOT_POOL_H
#define SLOT_POOL_H

#include "common.h"

struct FreeListPool;

void BuildFreeList(FreeListPool* pool, s32 slotSize, s32 count);
void InitSlotPool(FreeListPool* pool, s32 size, s32 count);
void InitAlignedSlotPool(FreeListPool* pool, s32 size, s32 count);
void* PopFreeSlot(FreeListPool* pool);
void* TakePoolSlot(FreeListPool* pool);
void* PopZeroedFreeSlot(FreeListPool* pool);
void PushFreeSlot(FreeListPool* pool, void* slot);

#endif
