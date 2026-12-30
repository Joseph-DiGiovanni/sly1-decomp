// SPDX-License-Identifier: CC0-1.0
// Inspector Carmelita Fox (Carmelita), as she chases Sly in Two to Tango or Duel by the Dragon, for example. The
// perch zones Sly passes through (CarmelitaPerchZone, trigger_volume.h) each give her a perch to leap
// to and an attack pattern (carmelita_attack_pattern.h) to fire her shock pistol with.
#ifndef CARMELITA_H
#define CARMELITA_H

#include "physics/collider.h"
#include "math/ramp_profile.h"
#include "audio/sound_level.h"
#include "objects/object_link.h"

struct BufferedStream;
struct ObjectPool;             // object_pool.h
struct ObjectNotice;           // object_message.h
struct StateGraph;             // state_graph.h
struct CarmelitaPerchZone;
struct CarmelitaAttackPattern; // carmelita_attack_pattern.h
struct StateWalker;            // state_machine.h
struct TransformObject;        // transform_object.h

// Carmelita::mode.
enum CarmelitaMode {
    CARMELITA_MODE_NONE = -1,   // before the first mode
    CARMELITA_MODE_TURN = 0,    // turns to her next perch
    CARMELITA_MODE_LEAP = 1,    // leaps to it
    CARMELITA_MODE_ATTACK = 2,  // takes aim between shots
    CARMELITA_MODE_FIRE = 3,    // fires one
    CARMELITA_MODE_IDLE = 4     // for a zone without an attack pattern, while Sly is in none, or while he is hurt
};

struct Carmelita : Collider {
    StateGraph* stateGraph;
    StateWalker* stateWalker; // plays her modes (CARMELITA_KEY_*)
    CarmelitaPerchZone* perchZone; // the zone whose perch she is on or on her way to
    ObjectList activeZones; // the zones Sly is in, the newest last
    BaseObject* footPoint;  // a point at her feet
    f32 heightOffset;       // how far above it her position is
    ObjectPool* shotPool;   // the shots of her pistol, by CarmelitaShotKind
    f32 nextShotTime;
    s32 perchZoneId;        // the zone the level's script put her in
    BaseObject* topProp;    // unused
    BaseObject* lowerModel; // unused
    BaseObject* handPoint;  // unused
    BaseObject* shortPropAnimation; // unused
    BaseObject* longPropAnimation; // unused
    BaseObject* shotTarget; // what she fires at
    TransformObject* playerSpot; // the target she moves to where Sly stands to fire at him
    s32 mode;               // CarmelitaMode
    f32 modeStartTime;      // unused
    f32 heading;            // the way she turns to
    f32 leapLeadTime;       // the length of the clip from her turn into her leap
    f32 leapStartTime;      // when that clip starts, to end as she lands
    f32 arrivalTime;        // when she lands
    RampProfileHead turnRamp;
    SoundLevelEntry* soundLevel; // the music's intensity while she attacks
    s32 barksEnabled;       // whether she calls after Sly
    f32 barkFarRange;       // the distances her voice carries
    f32 barkNearRange;
    s32 barkPending;        // set until her line has loaded and plays
    CarmelitaAttackPattern* lastAttackPattern;
    s32 shotsBeforePlayer;  // the shots at the pattern's targets left before one at Sly
    s32 turningDisabled;
    u8 reserved[4];
};

typedef char check_Carmelita[sizeof(Carmelita) == 0x5E0 ? 1 : -1];

void InitCarmelita(Carmelita* self);
void LoadCarmelita(Carmelita* self, BufferedStream* stream);
void StartCarmelita(Carmelita* self);
void PutCarmelitaInPerchZone(Carmelita* self, s32 zoneId);
void StepCarmelita(Carmelita* self, f32 dt);
void UpdateCarmelita(Carmelita* self, f32 dt);
s32 ChooseCarmelitaMode(Carmelita* self);
void SetCarmelitaPerchZone(Carmelita* self, CarmelitaPerchZone* zone);
void FireCarmelitaShot(Carmelita* self);
void PlaceCarmelitaOnPerch(Carmelita* self);
void LeapCarmelitaToPerch(Carmelita* self);
void StartCarmelitaBark(Carmelita* self);
void PlaceCarmelitaBark(Carmelita* self);
void HandleCarmelitaNotification(Carmelita* self, s32 kind, ObjectNotice* notice);
void SetCarmelitaMode(Carmelita* self, s32 mode);
void SetCurrentCarmelita(Carmelita* self);
void ClearCurrentCarmelita(Carmelita* self);
void InitCarmelitaAttackPattern(CarmelitaAttackPattern* self);
void LoadCarmelitaAttackPattern(CarmelitaAttackPattern* self, BufferedStream* stream);
void StartCarmelitaAttackPattern(CarmelitaAttackPattern* self);
TransformObject* ChooseAttackPatternTarget(CarmelitaAttackPattern* self);
void InitCarmelitaPerchZone(CarmelitaPerchZone* self);
void PostLoadCarmelitaPerchZone(CarmelitaPerchZone* self);
void HandleCarmelitaPerchZoneNotification(CarmelitaPerchZone* self, s32 kind, void* arg);

extern Carmelita* g_currentCarmelita;
extern ObjectLink g_carmelitaLoadLinks[];
extern ObjectLink g_carmelitaStartLinks[];
extern f32 g_carmelitaShotLifetimeScale[];

#endif
