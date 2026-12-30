// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_hurt.cpp.
#ifndef PLAYER_HURT_H
#define PLAYER_HURT_H

#include "common.h"
#include "player/player.h"
#include "objects/placed_object.h"
#include "math/point2.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"
#include "effects/ring_params.h"
#include "math/value_range.h"

struct Camera;
struct DeferredRequest;
struct FadedTransform;
struct HitRequest;
struct Player;
struct Point2;
struct RingAnchor;
struct RingEntry;
struct RingParams;
struct Vec4;

void ResolvePlayerRingAnchors(Player* self);
void StepPlayerHurt(Player* self);
void UpdatePlayerHurt(Player* self);
void SetPlayerHurtCallback(Player* self, PlayerHurtFn callback);
void RunPlayerHurtCallback(Player* self);
s32 ApplyHitToPlayer(Player* self, HitRequest* hit);
void ContinueAfterPlayerKnockback(Player* self);
void ContinueAfterPlayerKnockdown(Player* self);
void RecoverPlayerOrDie(Player* self);
void RestorePlayerMotionAfterHold(Player* self);
s32 IsPlayerImmuneToHit(Player* self, s32 kind);
void FinishPlayerDeath(Player* self);
s32 CompareRingEntryAngles(RingEntry* a, RingEntry* b);
void DrawRingAroundAnchors(Vec4* middle, s32 outlineCount, Point2* outline, s32 anchorCount, RingAnchor* anchors,
                           RingParams* params, DeferredRequest* request);
void DrawPlayerShockRing(DeferredRequest* request);
void DrawPlayerBurnRing(DeferredRequest* request);
void DrawPlayerElectricRollRing(DeferredRequest* request);
void QueuePlayerEffectRingDraw(Player* self, Camera* camera, FadedTransform* transform);
s32 GetPlayerHitPhase(Player* self);
void RecoverPlayerFromHit(Player* self);

extern RingAnchor g_playerRingAnchors[];
extern SpringGains g_hurtHoldVelocityGain;
extern RampProfile g_knockbackTurnAwayRamp;
extern Vec4 g_sinkVelocity;
extern PaddedQuadratic g_knockbackLandingVolumeCurve;
extern ValueRange g_knockbackLandingVolumeRange;
extern f32 g_hurtLandingSoundPitch;
extern f32 g_ringFillAngleStep;
extern Point2 g_ringSevenPoints[];
extern Point2 g_ringSeventeenPoints[];
extern PaddedQuadratic g_charmPulseFadeCurve;
extern PaddedQuadratic g_charmPulseWaveCurve;

#endif
