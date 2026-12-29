// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_leap.cpp.
#ifndef PLAYER_LEAP_H
#define PLAYER_LEAP_H

#include "common.h"
#include "objects/placed_object.h"
#include "math/quadratic_curve.h"
#include "math/value_range.h"

struct BaseObject;
struct Character;
struct Collider;
struct Player;
struct TargetHit;
struct Vec4;

void ComputeTargetArc(Player* self, TargetHit* target, f32 duration, Vec4* outLaunchVelocity, Vec4* outEndPosition,
                      Vec4* outEndVelocity);
void TossPlayerAtTarget(Player* self, TargetHit* target, f32 duration);
void ChooseTargetArcTime(Player* self, TargetHit* target, s32 count, Collider** list, f32* out);
f32 ScoreTargetCandidate(Player* self, TargetHit* candidate, s32 guardCount, Character** guards, TargetHit* out,
                         f32* outTime);
s32 CompareLandingDistance(TargetHit* a, TargetHit* b);
void ChooseBestTargetCandidate(Player* self, s32 itemCount, BaseObject** items, TargetHit* out, f32* outTime);
void RecordPlayerSafePlace(Player* self);

extern Vec4 g_targetArcEndOffset;
extern Vec4 g_hookArcEndOffset;
extern f32 g_climbableArcBackOffset;
extern f32 g_targetArcDurations[];
extern Vec4 g_landingFootingOffsets[];
extern Vec4 g_landingSearchMargin;
extern PaddedQuadratic g_landingCrowdCostCurve;
extern ValueRange g_landingCrowdCostRange;

#endif
