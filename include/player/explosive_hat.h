// SPDX-License-Identifier: CC0-1.0
// The functions and globals of explosive_hat.cpp.
#ifndef EXPLOSIVE_HAT_H
#define EXPLOSIVE_HAT_H

#include "common.h"
#include "math/quadratic_curve.h"

struct BodyContact;
struct Collider;
struct ExplosiveHat;
struct HitRequest;
struct ObjectNotice;
struct PlacedObject;
struct Player;

void DropPlayerExplosiveHat(Player* self);
s32 TestExplosiveHatIgnoresContact(ExplosiveHat* self, Collider* other);
void StepExplosiveHat(ExplosiveHat* self, f32 dt);
void HandleExplosiveHatContact(ExplosiveHat* self, BodyContact* contact, s32 end);
void HandleExplosiveHatNotification(ExplosiveHat* self, s32 kind, ObjectNotice* notice);
void InitHitRequest(HitRequest* self, s32 kind, PlacedObject* source);

extern f32 g_explosiveHatSpinRate;
extern f32 g_explosiveHatPushSpeed;
extern f32 g_explosiveHatUprightGain[];
extern f32 g_explosiveHatSpinGain[];
extern f32 g_explosiveHatPushGain[];
extern QuadraticCurve g_explosiveHatGainCurve;

#endif
