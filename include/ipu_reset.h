// SPDX-License-Identifier: CC0-1.0
// The functions and globals of ipu_reset.cpp.
#ifndef IPU_RESET_H
#define IPU_RESET_H

#include "common.h"

void StartIpuInputForReset(u32 control);
void ResetIpu(void);
extern char g_ipuLibraryVersion[];

#endif
