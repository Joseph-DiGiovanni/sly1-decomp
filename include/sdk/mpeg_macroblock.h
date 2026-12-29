// SPDX-License-Identifier: CC0-1.0
// The functions and globals of mpeg_macroblock.cpp.
#ifndef MPEG_MACROBLOCK_H
#define MPEG_MACROBLOCK_H

#include "common.h"
#include "sdk/mpeg_decoder.h"

struct MpegDecoder;
struct MpegMotionVector;
struct MpegPicture;

s32 PrepareMacroblockPrediction(MpegDecoder* self, s32 index, s32 pending, s32 type, s32 motionType,
                                MpegMotionVector* vectors, s32* select, s32* dualPrime);
void QueueMacroblockPredictions(MpegDecoder* self, s32 x, s32 y, s32 type, s32 motionType, MpegMotionVector* vectors,
                                s32* select, s32* dualPrime);
void QueuePrediction(MpegDecoder* self, MpegPicture* src, s32 srcField, s32 dstField, s32 dstY, s32 height, s32 x,
                     s32 y, s32 dx, s32 dy, s32 fieldRows, s32 average);
void FinishMacroblock(MpegDecoder* self, s32 index);

extern MpegBlockFn g_lumaBlockFunctions[];
extern MpegBlockFn g_chromaBlockFunctions[];

#endif
