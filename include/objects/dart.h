// SPDX-License-Identifier: CC0-1.0
// The dart (Dart) that the dart shooters (DartShooter, breakable.h) of A Cunning Disguise and
// A Daring Rescue fire at Sly or at a rat. It keeps turning toward its target, knocks Sly back, sticks in a barrel
// (Sly's too, while he hides in it), and fades after a while. The world keeps a queue of free darts
// (World::darts) that its shooters share.
#ifndef DART_H
#define DART_H

#include "physics/collider.h"
#include "objects/object_link.h"

struct BaseObject;
struct Collider;
struct PlacedObject;
struct Rat;
struct DartShooter;     // breakable.h
struct TriggeredEffect; // triggered_effect.h
struct AnimationPlayer; // pose_source.h
struct BufferedStream;

// Dart::state (SetDartState).
enum DartState {
    DART_STATE_NONE = -1,       // before the first state
    DART_STATE_FREE = 0,        // in the world's queue
    DART_STATE_HELD = 1,        // loaded in a shooter
    DART_STATE_FLYING = 2,      // in flight
    DART_STATE_SETTLING = 3,    // stuck in a barrel, quivering
    DART_STATE_LANDED = 4,      // stuck; fades after its delay, unless Sly is in the barrel
    DART_STATE_FADING = 5,      // fades out, then goes back to the queue
};

struct Dart : Collider {
    s32 state;              // DartState
    f32 stateStart;         // the time the state started
    f32 flightSpeed;
    f32 fireEffectPercent;  // the size, in percent, of the world's effect as it is fired
    f32 landEffectPercent;  // the same as it strikes something, when it has no effects of its own
    f32 fadeOutTime;
    f32 fadeDelay;          // how long it stays stuck before it fades
    ListLink dartLink;      // its link in World::darts
    Animation* landingClip; // its quivering as it sticks
    AnimationPlayer* landingPlayer; // plays landingClip
    PlacedObject* flightTarget; // what it flies at
    f32 flightTime;         // how long it takes to get there from where it is fired
    f32 aimHeight;          // how far above the target it aims
    DartShooter* shooter;   // the dart shooter it is loaded in or was fired from, until it lands
    TriggeredEffect* landEffect; // its effects as it strikes something
};

typedef char check_Dart[sizeof(Dart) == 0x590 ? 1 : -1];

void InitDart(Dart* self);
void RegisterDart(Dart* self);
void ReturnDartToQueue(Dart* self);
void CopyDart(Dart* self, Dart* src);
void LoadDart(Dart* self, BufferedStream* stream);
void HandleDartNotification(Dart* self, s32 kind, void* arg);
void StartDart(Dart* self);
void UpdateDart(Dart* self, f32 dt);
void SetDartState(Dart* self, s32 state);
void KnockBackFromDart(PlacedObject* dart, PlacedObject* receiver);
void UpdateFlyingDart(Dart* self, f32 dt);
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

extern ObjectLink g_dartLinks[1];
extern f32 g_dartKnockbackSpeed;
extern f32 g_dartKnockbackLift;
extern ObjectLink g_dartShooterLinks[3];

#endif
