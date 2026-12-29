// SPDX-License-Identifier: CC0-1.0
// The functions and globals of disc_access.cpp.
#ifndef DISC_ACCESS_H
#define DISC_ACCESS_H

#include "common.h"
#include "system/disc_sync.h"

struct DiscFileRange;

void ResetDiscSectorCheck(void);
s32 GetDiscFileRangeSize(DiscFileRange* range);
s32 NormalizeDiscPath(char* path);
s32 RefreshDiscType(void);
void SetMediaModeForGameDisc(void);
void InitDiscAccessModule(void);
void StepDiscSectorCheck(void);
void FormatDiscPath(char* out, const char* name, s32 withDevice);
void StartDiscReadUntilAccepted(s32 sector, s32 count, void* buffer);
void StartLowLevelDiscReadUntilAccepted(s32 sector, s32 count, void* buffer);
s32 TestDiscReadDone(s32 wait);

extern u8 g_discCheckSectorBuffer[DISC_SECTOR_SIZE] __attribute__((aligned(64)));
extern s32 g_discType;
extern s32 g_lastDiscReadResult;
extern s32 g_discReadErrors[6];

#endif
