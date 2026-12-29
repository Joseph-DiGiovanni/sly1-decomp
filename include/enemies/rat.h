// SPDX-License-Identifier: CC0-1.0
// The rat (Rat) of Paris, Into the Machine, A Cunning Disguise and The Gunboat Graveyard. It idles
// and wanders about its home; when Sly comes near it runs off with its neighbors to a rat hole
// (RatHole, transform_object.h), hides inside for a while and comes out once he is gone. It hops when
// stuck. Hit, it drops coins and leaves. It is drawn as a flipbook that turns a frame each time the
// rat has moved a set distance.
#ifndef RAT_H
#define RAT_H

#include "physics/collider.h"
#include "math/value_range.h"
#include "objects/object_link.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"

struct BodyContact;
struct BufferedStream;
struct Camera;
struct FadedTransform;
struct ObjectEvent;
struct RatHole;         // transform_object.h
struct TriggeredEffect; // triggered_effect.h
struct AimSpot;         // aim_spot.h

// Rat::state (SetRatState).
enum RatState {
    RAT_STATE_NONE = -1,   // before the first state
    RAT_STATE_IDLE = 0,    // stands still for a moment
    RAT_STATE_WANDER = 1,  // runs to a random point about its home
    RAT_STATE_FLEE = 2,    // runs to a rat hole
    RAT_STATE_CAUGHT = 3,  // hit: drops its coins and leaves the world
    RAT_STATE_HIDDEN = 4,  // inside the rat hole
};

// The frames each of a rat's cycles holds.
#define RAT_FRAME_CAPACITY 16

struct Rat : Collider {
    s32 state;              // RatState
    f32 stateStart;         // the time the state started
    f32 stateEnd;           // the time it ends
    f32 nextSoundTime;      // when it next squeaks
    s32 frame;              // the frame of the cycle it shows
    s32 wanderFrameCount;
    PlacedObject* wanderFrames[RAT_FRAME_CAPACITY];
    s32 fleeFrameCount;
    PlacedObject* fleeFrames[RAT_FRAME_CAPACITY];
    PlacedObject* idleObject; // what it shows idle
    f32 wanderFrameDistance; // how far it moves wandering before the next frame
    f32 fleeFrameDistance;  // the same fleeing
    TriggeredEffect* catchEffect; // the effects of its being caught
    AimSpot* aimSpot;       // where Sly's attacks aim at it; out of the world while it hides
    ListLink ratLink;       // its link in World::rats
    ValueRange idleTime;    // the seconds it idles
    f32 wanderRadius;       // how far from its home it wanders
    f32 wanderSpeed;
    f32 fleeSpeed;
    f32 currentSpeed;       // the speed its floor contacts drive it at (ResolveRatContact)
    f32 hopSpeed;           // the upward speed of its hop when stuck
    f32 neighborRadius;     // how near another rat must be to flee with it, and how far it runs to a rat hole
    Vec4 heading;           // the way to its wander point or rat hole
    Vec4 wanderPoint;
    Vec4 frameAdvancePos;   // where it was when its frame last changed
    RatHole* hole;          // the rat hole it flees to
    s32 coinDropCount;      // the coins it drops (CoinDropCount)
    s32 coinDropSkipsAssist; // set, its drop does not count toward the next bonus or life
};

typedef char check_Rat[sizeof(Rat) == 0x670 ? 1 : -1];

void InitRat(Rat* self);
void LoadRat(Rat* self, BufferedStream* stream);
void StartRat(Rat* self);
void RegisterRat(Rat* self);
void UnregisterRat(Rat* self);
void CopyRat(Rat* self, Rat* src);
void StepRat(Rat* self, f32 dt);
void UpdateRat(Rat* self, f32 dt);
void ComputeRatContactMaterial(Rat* self, BodyContact* contact);
void ResolveRatContact(Rat* self, BodyContact* contact, s32 index);
void DrawRatTree(Rat* self, Camera* camera, FadedTransform* parentTransform);
s32 HandleRatObjectEvent(Rat* self, ObjectEvent* event);
void ChooseRatHole(Rat* self);
void SetRatHidden(Rat* self, s32 hidden);
void SetRatState(Rat* self, s32 state);
void RegisterRatHole(RatHole* self);
void UnregisterRatHole(RatHole* self);

extern ObjectLink g_ratLoadLinks[];
extern ObjectLink g_ratStartLinks[];
extern RampProfile g_ratTurnRamp;
extern PaddedQuadratic g_ratApproachCurve;

#endif
