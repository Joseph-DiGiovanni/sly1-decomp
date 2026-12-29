// SPDX-License-Identifier: CC0-1.0
// The functions and globals of request_thread.cpp.
#ifndef REQUEST_THREAD_H
#define REQUEST_THREAD_H

#include "common.h"

struct RequestRing;

void RunRequestThread(RequestRing* ring);
s32 StartRequestThread(void);
s32 WakeThreadOrQueueWake(s32 thread);
extern const char g_requestThreadErrorText[];
extern s32 g_requestThreadId;

#endif
