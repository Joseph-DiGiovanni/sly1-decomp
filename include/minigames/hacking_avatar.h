// SPDX-License-Identifier: CC0-1.0
// The avatar Bentley drives in Bentley Comes Through (hacking_avatar.cpp).
#ifndef HACKING_AVATAR_H
#define HACKING_AVATAR_H

#include "player/controllable.h"
#include "effects/effect_spawner.h"
#include "objects/object_link.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"
#include "math/value_range.h"

struct BaseObject;
struct BodyContact;
struct HitRequest;
struct PadRecord;
struct PlacedObject;
struct Animation;       // animation.h
struct AnimationPlayer; // pose_source.h
struct StateGraph;      // state_graph.h
struct StateWalker;     // state_machine.h

#define HACKING_AVATAR_STATE_ANIM_COUNT 4
#define HACKING_AVATAR_PLACE_POINT_CAPACITY 32
#define HACKING_AVATAR_ITEM_CAPACITY 16

// The avatar Bentley drives in Bentley Comes Through: the left stick drives, the right stick aims and fires, and 13
// security codes are to be collected. A touch of a loose item takes one of its health bars, but not while the clip of
// the last one plays; with none left it is hit, and fails unless a lucky charm saves it.
struct HackingAvatar : Controllable {
    s32 state;              // HackingAvatarState
    f32 stateTime;
    Animation* stateAnims[HACKING_AVATAR_STATE_ANIM_COUNT]; // the clips of the states up to failed
    AnimationPlayer* animPlayer; // the player of the state's clip
    EffectSpawner* exhaustSpawner;
    ValueRange exhaustRate; // the spawner's rate at full throttle
    s32 recovering;         // a lucky charm just saved it: a hit only knocks it back, and it flashes red
    f32 hitTime;            // when that hit came
    f32 hitEndTime;         // when its clip ended; TIME_NEVER while it plays
    f32 heading;            // where the left stick drives it
    f32 aimHeading;         // where the right stick aims the turret
    Vec4 desiredVelocity;
    PlacedObject* turret;
    StateGraph* walkerGraph;
    StateWalker* walker;    // fires while the right stick is held
    f32 accelScale;         // the left stick's strength, at least g_hackingAvatarMinAccelScale
    f32 exhaustScale;       // and at least g_hackingAvatarMinExhaustScale; 0 out of the driving state
    BaseObject* bodyModel;  // unused
    Animation* hitClip;     // the clip of a hit that takes a health bar
    AnimationPlayer* hitPlayer; // its player while it runs
    s32 hitPending;         // a touch took a health bar
    BaseObject* touchedItem; // the loose item that touched it with no health bar left
    BaseObject* collectedCode; // the code it just touched
    f32 baseRadius;         // its radius, but for the swelling of a hit
    s32 codesCollected;
    s32 hitsLeft;           // the health bars left
    s32 placePointCount;
    BaseObject* placePoints[HACKING_AVATAR_PLACE_POINT_CAPACITY]; // where items are put back into play
    s32 itemCount;
    PlacedObject* items[HACKING_AVATAR_ITEM_CAPACITY]; // the avatar itself, then the items
};

typedef char check_HackingAvatar[sizeof(HackingAvatar) == 0x760 ? 1 : -1];

void InitHackingAvatar(HackingAvatar* self);
void StartHackingAvatar(HackingAvatar* self);
void UpdateHackingAvatar(HackingAvatar* self, f32 dt);
void ShowHackingAvatarCounters();
void ControlHackingAvatar(HackingAvatar* self, PadRecord* pad, f32 dt);
void StepHackingAvatar(HackingAvatar* self, f32 dt);
void NoteHackingAvatarContact(HackingAvatar* self, BodyContact* contact, s32 end);
void ResolveHackingAvatarContact(HackingAvatar* self, BodyContact* contact, s32 end);
s32 IsHackingAvatarImmuneToHit(HackingAvatar* self, s32 kind);
s32 ApplyHitToHackingAvatar(HackingAvatar* self, HitRequest* request);
s32 GetHackingAvatarHitPhase(HackingAvatar* self);
void FinishHackingAvatarHit(HackingAvatar* self);
void PushHackingAvatarAway(void* hitter, void* avatar);
void KnockBackHackingAvatar(HackingAvatar* self, BaseObject* hitter);
void SetHackingAvatarState(HackingAvatar* self, s32 state);
void AddHackingAvatarPlacePoint(HackingAvatar* self, BaseObject* point);
void PlaceHackingAvatarItem(HackingAvatar* self, PlacedObject* item);

extern ObjectLink g_hackingAvatarLinks[];
extern s32 g_hackingCodeTotal;
extern f32 g_hackingAvatarHitRadius;
extern PaddedQuadratic g_hackingAvatarStepScaleCurve;
extern RampProfileHead g_hackingAvatarAimRamp;
extern PaddedQuadratic g_hackingAvatarHitFadeCurve;
extern PaddedQuadratic g_hackingAvatarHitPulseCurve;
extern f32 g_hackingAvatarTopSpeed[];
extern f32 g_hackingAvatarMinAccelScale;
extern f32 g_hackingAvatarMaxAcceleration;
extern f32 g_hackingAvatarMinExhaustScale;
extern RampProfileHead g_hackingAvatarTurnRamp;
extern f32 g_hackingAvatarPushSpeed;
extern ValueRange g_hackingAvatarItemSpeedRange;
extern ValueRange g_hackingAvatarItemSpinRange[];

#endif
