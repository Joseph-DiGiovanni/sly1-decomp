// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_gait.cpp.
#ifndef PLAYER_GAIT_H
#define PLAYER_GAIT_H

#include "common.h"

struct AnimationPlayer;
struct BlendAnimation;
struct BlendKeyRange;
struct Character;
struct GaitClip;
struct PlacedObject;
struct Vec4;

void CreateGaitBlend(Character* self, GaitClip* clips, BlendAnimation** out);
void SumGaitVelocities(s32 count, GaitClip* clips, BlendKeyRange* planted, Vec4* out);
void PredictGaitFoothold(Character* self, GaitClip* clips, f32 swingRemaining, f32 fastShare, s32 slow, s32 fast,
                         Vec4* foothold);
s32 CastSegmentAgainstColliders(PlacedObject* self, Vec4* from, Vec4* to, f32* ratio);
s32 FillBlendWeightGrid(s32 stride, s32 rowCount, s32 columnCount, void* out, ...);
void UpdateGaitBlendWeights(Character* self, GaitClip* clips, BlendAnimation* blend, AnimationPlayer* player);
void SetGaitBlendFromStick(f32 stickHeading, f32 stickLevel, Character* self, GaitClip* clips, BlendAnimation* blend);

extern s32 g_leftFootStepMarkers[];
extern s32 g_rightFootStepMarkers[];
extern s32 g_gaitRangeCounts[];
extern s32 g_gaitRangeOffsets[];

#endif
