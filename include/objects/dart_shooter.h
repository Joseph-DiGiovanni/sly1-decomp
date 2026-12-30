// SPDX-License-Identifier: CC0-1.0
// The functions and globals of dart_shooter.cpp. The dart shooter itself is DartShooter (breakable.h).
#ifndef DART_SHOOTER_H
#define DART_SHOOTER_H

#include "common.h"
#include "objects/object_link.h"

struct BaseObject;
struct Collider;
struct DartShooter;     // breakable.h
struct Rat;

void InitDartShooter(DartShooter* self);
void HandleDartShooterNotification(DartShooter* self, s32 kind, void* arg);
void PostLoadDartShooter(DartShooter* self);
void TargetPlayerWithDartShooter(DartShooter* self);
void StartDartShooter(DartShooter* self);
void UpdateDartShooter(DartShooter* self, f32 dt);
s32 TestDartShooterIgnoresContact(DartShooter* self, Collider* other);
void BreakDartShooter(DartShooter* self);
void SetDartShooterKey(DartShooter* self, s32 key);
void UpdateDartShooterAim(DartShooter* self, s32* key);
s32 AcquireDart(DartShooter* self);
void FireHeldDart(DartShooter* self);
void FreeEarliestStuckDart(DartShooter* self);
Rat* FindRatInRange(DartShooter* self);
void AddDartShooterRatId(DartShooter* self, s32 ratId);
void ClearDartShooterRange(DartShooter* self);
void NoteObjectInDartShooterRange(DartShooter* self, BaseObject* object);

extern ObjectLink g_dartShooterLinks[3];

#endif
