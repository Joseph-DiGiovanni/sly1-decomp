// SPDX-License-Identifier: CC0-1.0
// The functions and globals of heap.cpp.
#ifndef HEAP_H
#define HEAP_H

#include "common.h"

struct LibraryState;

#ifdef __cplusplus
extern "C" {
#endif
void* AllocateRuntimeMemory(u32 size);
void* AllocateSignalTable(struct LibraryState* state, s32 size);
void FreeRuntimeMemory(void* block);
#ifdef __cplusplus
}

#include "system/recursive_lock.h"

struct DiscFileRange;

void ClearDiscFileRange(DiscFileRange* range);
void InitHeap(void);
void* ReservePermanentMemory(s32 size);
void CheckAllocationSize(s32 size);
void* AllocateFrontMemory(s32 size);
void ResetFrontMemory(void);
void* CopyToFrontMemory(s32 size, void* src);
void* AllocateZeroedFrontMemory(s32 size);
void PushBackMemoryMark(void);
void* AllocateBackMemory(s32 size);
void* AllocateZeroedBackMemory(s32 size);
void PopBackMemoryMark(void);
void* AllocateObjectMemory(u32 size);
void FreeObjectMemory(void* object);
void CopyQuadwords(void* dst, const void* src, s32 count);
void CopyMemory(void* dst, const void* src, u32 size);

extern u8* g_heapBottom;
extern u8* g_permanentCursor;
extern u8* g_frontResetMark;
extern u8* g_frontCursor;
extern u8* g_backCursor;
extern u8* g_heapTop;
extern RecursiveLock g_heapLock;
extern s32 g_backMarkIndex;
extern u8* g_backMarks[];
extern u8* g_heapStart;
extern u8* g_heapEnd;
#endif

#endif
