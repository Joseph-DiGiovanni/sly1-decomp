// SPDX-License-Identifier: CC0-1.0
// The functions of mpeg_motion_compensation.c.
#ifndef MPEG_MOTION_COMPENSATION_H
#define MPEG_MOTION_COMPENSATION_H

#include "common.h"

struct MpegBlockPart;

#ifdef __cplusplus
extern "C" {
#endif
void FetchLumaBlock(struct MpegBlockPart* part);
void FetchChromaBlock(struct MpegBlockPart* part);
void FetchLumaBlockHalfVertical(struct MpegBlockPart* part);
void FetchChromaBlockHalfVertical(struct MpegBlockPart* part);
void FetchLumaBlockHalfHorizontal(struct MpegBlockPart* part);
void FetchChromaBlockHalfHorizontal(struct MpegBlockPart* part);
void FetchLumaBlockHalfBoth(struct MpegBlockPart* part);
void FetchChromaBlockHalfBoth(struct MpegBlockPart* part);
void BlendLumaBlock(struct MpegBlockPart* part);
void BlendChromaBlock(struct MpegBlockPart* part);
void BlendLumaBlockHalfVertical(struct MpegBlockPart* part);
void BlendChromaBlockHalfVertical(struct MpegBlockPart* part);
void BlendLumaBlockHalfHorizontal(struct MpegBlockPart* part);
void BlendChromaBlockHalfHorizontal(struct MpegBlockPart* part);
void BlendLumaBlockHalfBoth(struct MpegBlockPart* part);
void BlendChromaBlockHalfBoth(struct MpegBlockPart* part);
void AddAndClampMacroblock(u8* destination, const u8* prediction, const u8* residual);
void ClampMacroblock(u8* destination, const u8* buffer);
#ifdef __cplusplus
}
#endif

#endif
