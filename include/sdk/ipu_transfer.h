// SPDX-License-Identifier: CC0-1.0
// The functions of ipu_transfer.cpp.
#ifndef IPU_TRANSFER_H
#define IPU_TRANSFER_H

#include "common.h"

struct IpuDmaState;

void StartIpuOutputTransfer(u32 control);
void StartIpuInputTransfer(u32 control);
void SaveIpuDmaChannels(IpuDmaState* out);
void RestoreIpuDmaChannels(IpuDmaState* state);
u32 SyncIpu(s32 mode, s32);

#endif
