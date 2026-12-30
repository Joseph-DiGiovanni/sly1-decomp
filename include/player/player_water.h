// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_water.cpp.
#ifndef PLAYER_WATER_H
#define PLAYER_WATER_H

#include "common.h"
#include "math/ramp_profile.h"

struct Collider;
struct LiquidVolume;
struct Player;
struct Vec4;

void UpdatePlayerWaterContact(Player* self);
s32 ProbeColliderSurfaceAtPlayer(Player* self, Collider* collider, Vec4* surface);
void ApplyPlayerLiquidContact(Player* self, LiquidVolume* liquid, f32 dt);

extern f32 g_hitRecoverHopSpeed;
extern f32 g_waterProbeTop;
extern f32 g_waterProbeBottom;
extern f32 g_waterChestHeight;
extern f32 g_swimDrag;
extern RampProfile g_swimSurfaceRamp;

#endif
