// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_air.cpp.
#ifndef PLAYER_AIR_H
#define PLAYER_AIR_H

#include "common.h"
#include "objects/placed_object.h"
#include "math/quadratic_curve.h"
#include "math/value_range.h"

struct BodyContact;
struct Collider;
struct MeshEdge;
union MeshFeature;
struct PadRecord;
struct PlacedObject;
struct Player;
struct Vec4;

void StepPlayerInAir(Player* self);
void ControlPlayerInAir(Player* self, PadRecord* pad);
s32 ComputeLedgeEdgeNormal(Collider* self, Collider* collider, MeshEdge* edge, Vec4* outNormal);
s32 IsLedgeUsable(Collider* self, Vec4* point, Vec4* facing);
s32 ComputeLedgeFacing(Collider* self, Collider* part, Vec4* point, s32 kind, MeshFeature feature, Vec4* outFacing);
BodyContact* FindPlayerLedgeContact(Player* self, s32* outSide, Vec4* outFacing);
s32 ChoosePlayerGroundState(Player* self);
void SendDiveLandingEvents(Player* self);
s32 IsPlayerStuckInAir(Player* self);
void UpdatePlayerInAir(Player* self);
s32 SolveArrivalTimeAtHeight(Player* self, Vec4* start, Vec4* velocity, Vec4* target, Vec4* targetVel, f32* time);
void ComputePlayerJumpVelocity(Player* self, Vec4* velocity);
void ComputeLeapLaunchVelocity(PlacedObject* self, Vec4* velocity);
void ComputeDoubleJumpVelocity(PlacedObject* self, Vec4* velocity);

extern f32 g_jumpSubStateDuration;
extern f32 g_airFaceVelocitySpeed;
extern f32 g_airAccelGain;
extern f32 g_airBrakeGain;
extern f32 g_airSideGain;
extern f32 g_jumpAirAccelGain;
extern f32 g_jumpAirBrakeGain;
extern f32 g_jumpAirSideGain;
extern f32 g_jumpStickFullWindow;
extern f32 g_jumpStickTapDuration;
extern f32 g_airFallSpeedLimit;
extern f32 g_airFallLimitGain;
extern f32 g_holdJumpRiseSpeed;
extern f32 g_jumpApexHeight;
extern f32 g_highJumpRiseSpeed;
extern f32 g_ledgeJumpRiseSpeed;
extern f32 g_launchedVelocityGain[];
extern f32 g_diveCollectionVelocityGain[];
extern f32 g_doubleJumpLeapDelay[];
extern Vec4 g_ledgeProbeSegments[];
extern f32 g_ledgeClearanceBack;
extern f32 g_ledgeClearanceHeight;
extern f32 g_diveLandingRadius;
extern f32 g_diveLandingCoinRadius;
extern f32 g_diveLandingPushSpeed;
extern f32 g_diveLandingStrengthPerMass;
extern ValueRange g_diveLandingHeightBand;
extern f32 g_jumpAttackLandDelay;
extern f32 g_diveLandingDelay;
extern f32 g_leapMaxVelocityChange;
extern QuadraticCurve g_leapLaunchRiseCurve;
extern ValueRange g_leapLaunchRiseRange[];
extern QuadraticCurve g_doubleJumpRiseCurve;
extern ValueRange g_doubleJumpRiseRange;

#endif
