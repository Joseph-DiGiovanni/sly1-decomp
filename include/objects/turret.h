// SPDX-License-Identifier: CC0-1.0
// The fixed turret Sly works through the Binocucom's sight (turret.cpp).
#ifndef TURRET_H
#define TURRET_H

#include "player/controllable.h"
#include "math/value_range.h"
#include "objects/object_link.h"

struct Collider;
struct Controllable;
struct ObjectNotice;
struct PadRecord;
struct PlacedObject;
struct SequencePermissions;
struct StepSequence;
struct Agent;       // agent.h
struct ObjectPool;  // object_pool.h
struct StateGraph;  // state_graph.h
struct StateWalker; // state_machine.h

// A fixed gun that Sly works through the Binocucom's turret sight to cover someone: Murray, at the
// blasting stations of Murray's Big Gamble and The King of the Hill, or himself in A Temporary Truce,
// where Carmelita shoots while a command queue drives him. The sight's crosshair turns red on whoever
// must not be hit and yellow on a guard. Enemies hunt the one it covers, and pickups fly to him.
#define TURRET_HIGHLIGHT_CAPACITY 16
struct Turret : Controllable {
    StateGraph* stateGraph;
    StateWalker* stateWalker; // at a TURRET_KEY_*
    ObjectPool* pool;       // its shots
    BaseObject* cameraAnchor; // where the camera looks from while it is active
    Controllable* covered;  // the character it covers
    Agent* coveredAgent;    // the same, when it is an agent and not the player
    s32 pressArmed;         // set between the PRESS markers of the covered agent's clip; unused
    u8 reserved[4];
    s32 alignsCamera;       // the camera takes its rotation when it becomes active
    s32 looksAtFramedObject; // in TARGET_CAMERA_MODE_AIM the camera looks at its framed object, not along the stick
    s32 highlightCount;
    BaseObject** highlightObjects; // objects, besides the guards, that turn the crosshair yellow
    s32* highlightIds;      // their ids
    s32 cameraMode;         // the TargetCameraMode it is worked in
    f32 baseYaw;            // its own direction, from which the camera may turn by the two ranges
    f32 basePitch;
    ValueRange pitchRange;
    ValueRange yawRange;
};

typedef char check_Turret[sizeof(Turret) == 0x660 ? 1 : -1];

void InitTurret(Turret* self);
void AddTurretHighlightId(Turret* self, s32 id);
void StartTurret(Turret* self);
void UpdateTurret(Turret* self, f32 dt);
void ControlTurret(Turret* self, PadRecord* pad, f32 dt);
void HandleTurretActivation(Turret* self, s32 active);
s32 IsTurretSightTarget(Turret* self, Collider* collider);
void AimTurret(Turret* self);
void FireTurret(Turret* self);
void HandleTurretNotification(Turret* self, s32 kind, ObjectNotice* notice);
s32 TestTurretIgnoresContact(Turret* self, Collider* other);
void StartTurretKeyScene(Turret* self, s32 mode, PlacedObject* other);
void GetTurretSequencePermissions(Turret* self, StepSequence* sequence, SequencePermissions* permissions);
Controllable* GetTurretEnemyTarget(Turret* self);

extern ObjectLink g_turretLinks[3];

#endif
