// SPDX-License-Identifier: CC0-1.0
// Murray on foot, whom Sly covers from a turret (murray.cpp).
#ifndef MURRAY_H
#define MURRAY_H

#include "characters/agent.h"
#include "objects/object_link.h"

struct BaseObject;
struct HitRequest;
struct ObjectEvent;
struct ObjectNotice;
struct PlacedObject;
struct Animation; // animation.h
struct Turret;    // turret.h

// Murray, Sly's partner, on foot in Murray's Big Gamble and The King of the Hill, where Sly covers him
// from a turret. He walks the way the level's script gives him. When enemies come out the script adds
// them to his threats, and he runs to a cover spot until they are gone. A hit is the end of him unless
// Sly wears a lucky charm; one of Sly's own shots always is.
#define MURRAY_THREAT_CAPACITY 4
struct Murray : Agent {
    s32 threatCount;
    PlacedObject* threats[MURRAY_THREAT_CAPACITY];
    BaseObject* walkTarget; // where he walks to while no threat is near
    BaseObject* coverSpot;  // where he waits while one is
    Turret* turret;         // the turret that covers him
    s32 hitKind;            // the HitKind of his last hit
    s32 hitByTurretShot;    // set when it was one of Sly's shots
    Animation* defeatClip;
    Animation* hurtClip;
    Animation* defeatClipSink; // the same for a HIT_KIND_SINK
    Animation* hurtClipSink;
    u8 reserved[8];
};

typedef char check_Murray[sizeof(Murray) == 0xC50 ? 1 : -1];

void InitMurray(Murray* self);
void StartMurray(Murray* self);
void EnterMurrayState(Murray* self, s32 previousState, Animation* clip);
void LeaveMurrayState(Murray* self, s32 nextState);
void UpdateMurrayGoal(Murray* self, s32 onEntry);
void UpdateMurrayState(Murray* self);
s32 IsMurrayImmuneToHit(Murray* self, s32 hitKind);
s32 ApplyHitToMurray(Murray* self, HitRequest* request);
s32 HandleMurrayObjectEvent(Murray* self, ObjectEvent* event);
s32 CanMurraySeeThreat(Murray* self);
s32 CanMurrayAttackTarget(Murray* self);
s32 AddMurrayThreat(Murray* self, PlacedObject* threat);
void SetMurrayCoverSpot(Murray* self, BaseObject* spot);
void SetMurrayWalkTarget(Murray* self, BaseObject* target);
void StartMurrayKeyScene(Murray* self, s32 mode, PlacedObject* object);
s32 GetMurrayHitPhase(Murray* self);
void HandleMurrayNotification(Murray* self, s32 kind, ObjectNotice* notice);

extern ObjectLink g_murrayStartLinks[];

#endif
