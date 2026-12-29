// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_contact.cpp.
#ifndef PLAYER_CONTACT_H
#define PLAYER_CONTACT_H

#include "common.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"

struct Camera;
struct Collider;
struct FadedTransform;
struct LiquidVolume;
struct Player;
struct Vec4;

void QueuePlayerEffectRingDraw(Player* self, Camera* camera, FadedTransform* transform);
s32 GetPlayerHitPhase(Player* self);
void RecoverPlayerFromHit(Player* self);
void UpdatePlayerWaterContact(Player* self);
s32 ProbeColliderSurfaceAtPlayer(Player* self, Collider* collider, Vec4* surface);
void ApplyPlayerLiquidContact(Player* self, LiquidVolume* liquid, f32 dt);

extern PaddedQuadratic g_charmPulseFadeCurve;
extern PaddedQuadratic g_charmPulseWaveCurve;
extern f32 g_hitRecoverHopSpeed;
extern f32 g_waterProbeTop;
extern f32 g_waterProbeBottom;
extern f32 g_waterChestHeight;
extern f32 g_swimDrag;
extern RampProfile g_swimSurfaceRamp;

#endif
