// SPDX-License-Identifier: CC0-1.0
// The functions and globals of world_update.cpp.
#ifndef WORLD_UPDATE_H
#define WORLD_UPDATE_H

#include "common.h"
#include "math/ramp_profile.h"

struct World;

void StepMemoryChecksum(void);
void UpdateWorldGameTime(World* self, f32 dt);
void SavePreviousPartPositions(World* self);
void UpdateWorldStepClock(World* self, f32 dt);
void UpdateWorldBrightness(World* self, f32 dt);
void UpdateWorld(World* self, f32 dt);

extern RampProfile g_brightnessFallRamp;
extern RampProfileHead g_brightnessRiseRamp;
extern s32 g_memoryChecksumFailed;

#endif
