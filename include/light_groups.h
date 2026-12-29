// SPDX-License-Identifier: CC0-1.0
// The functions and globals of light_groups.cpp.
#ifndef LIGHT_GROUPS_H
#define LIGHT_GROUPS_H

#include "common.h"

struct Light;
struct Vec4;
struct World;

s32 CompareLightsForGrouping(void* a, void* b);
void UploadLightVolumes(World* world);
s32 CollectLightsForSphere(World* world, const Vec4* center, f32 radius, u32 allowedFlags, s32 maxLights,
                           s32* staticCount, s32* outCount, Light** out);
extern s32 g_lightingChangeFrame;
extern s32 g_hasDynamicLights;
extern Light* g_sortedLights[];
extern s32 g_lightGroupCount;

#endif
