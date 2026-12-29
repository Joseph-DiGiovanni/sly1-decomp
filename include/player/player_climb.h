// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_climb.cpp.
#ifndef PLAYER_CLIMB_H
#define PLAYER_CLIMB_H

#include "common.h"
#include "math/ramp_profile.h"

struct Climbable;
struct Mat3;
struct PadRecord;
struct Player;

void CreatePlayerClimbBlend(Player* self);
void ComputeClimbFrameAt(Player* self, Climbable* climbable, Mat3* out, f32 length);
void StepPlayerClimbing(Player* self);
void ControlPlayerClimbing(Player* self, PadRecord* pad);
void PinPlayerToClimbable(Player* self);
void SetPlayerClimbDrive(Player* self, s32 mode);
void GrabClimbable(Player* self, Climbable* climbable);

extern f32 g_climbFinishMargin;
extern f32 g_climbStartMargin;
extern f32 g_climbSteepSlope;
extern f32 g_climbTurnSlopeLimit;
extern f32 g_climbUnusedFloat;
extern f32 g_climbProbeDistance;
extern f32 g_climbSpeedEaseRate;
extern f32 g_climbTurnThreshold;
extern f32 g_climbFrameProbeStep;
extern RampProfile g_climbPoseOffsetRamp;

#endif
