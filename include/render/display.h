// SPDX-License-Identifier: CC0-1.0
// The functions and globals of display.cpp.
#ifndef DISPLAY_H
#define DISPLAY_H

#include "common.h"
#include "render/gs_display.h"
#include "render/gs_double_buffer.h"

struct DmaChannel;
struct GsColor;

void ApplyFieldDisplayOffset(void);
s32 HandleVblankStart(s32 cause);
void WaitForVblank(void);
void FlipDisplayFrame(void);
void ApplyPendingDisplayFlip(void);
void ResetDisplayBuffers(void);
s32 HandleGsFinish(s32 cause);
void SendGsPacketAndWait(DmaChannel* channel, void* chain);
void BuildScreenClearPacket(u8* buffer, GsColor color, s32 depthOnly);
void InitDisplay(void);
void SendPacketToBothBuffers(void* chain);
void ClearBothFrameBuffers(void);
void FadeScreenToBlack(f32 seconds);

extern u8 g_blackClearPacket[SCREEN_CLEAR_PACKET_QWORDS * 16] __attribute__((aligned(16)));
extern u8 g_frameClearPacket[SCREEN_CLEAR_PACKET_QWORDS * 16] __attribute__((aligned(16)));
extern u8 g_depthClearPacket[SCREEN_CLEAR_PACKET_QWORDS * 16] __attribute__((aligned(16)));
extern s32 g_evenFieldCountdownStart;
extern s32 g_evenFieldCountdown;
extern DisplayDoubleBuffer g_displayDoubleBuffer __attribute__((aligned(16)));
extern s32 g_displayFrameCounter;
extern s32 g_drawFieldParity;
extern s32 g_displayFieldParity;
extern s32 g_displayFieldMode;

#endif
