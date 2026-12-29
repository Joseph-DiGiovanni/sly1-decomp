// SPDX-License-Identifier: CC0-1.0
// The functions and globals of tlb.cpp.
#ifndef TLB_H
#define TLB_H

#include "common.h"

s32 SetUpTlbForMemory(void);
s32 SetUpTlbEntries(void);
extern const char g_tlbReportFormat[];
extern const char g_tlbKernelOverflowText[];
extern const char g_tlbDefaultOverflowText[];
extern const char g_tlbExtendedOverflowText[];

#endif
