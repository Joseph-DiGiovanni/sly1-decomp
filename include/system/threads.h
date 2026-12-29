// SPDX-License-Identifier: CC0-1.0
// The functions and globals of threads.cpp.
#ifndef THREADS_H
#define THREADS_H

#include "common.h"
#include "system/thread_params.h"

struct RecursiveLock;

s32 CreateLockSemaphore(s32 initCount, s32 maxCount);
void InitRecursiveLock(RecursiveLock* self);
void EnterRecursiveLock(RecursiveLock* self);
void LeaveRecursiveLock(RecursiveLock* self);
void CreateRenderThread(void);

extern u8 g_renderThreadStack[] __attribute__((aligned(16)));
extern ThreadIds g_threadIds;

#endif
