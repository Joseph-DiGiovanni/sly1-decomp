// SPDX-License-Identifier: CC0-1.0
// LiquidVolume (g_liquidVolumeClass): deep water, the swamp's ooze and the like, a collider whose mesh is
// a body of liquid. What sinks into it floats up against gravity and is dragged by its flow
// (ApplyColliderLiquidContact); what falls into it splashes. Water drowns Sly, or takes a charm and puts
// him back at one of its return points.
#ifndef LIQUID_VOLUME_H
#define LIQUID_VOLUME_H

#include "world/activation_group.h"
#include "physics/collider.h"
#include "objects/contact_hazard.h"

struct BodyContact;
struct Collider;
struct ColliderAttachment;
struct HazardReturnPoints;
struct HitRequest;
struct Vec4;
struct World;

struct LiquidVolume : Collider {
    ColliderAttachment* floaters; // the colliders in it, linked by ColliderAttachment::nextOwn
    ObjectSet group;        // what the world updates together (RegisterActivationGroup): the volume, then its floaters
    Vec4 flowVelocity;      // how the liquid runs, in the volume's frame
    s32 splashes;           // set, what falls in or moves in it splashes
    s32 splashSoundEnabled; // a controllable moving in it makes a splash sound; that of falling in plays either way
    s32 splashBurstEnabled; // what moves fast in it throws up droplets
    s32 drownsPlayer;       // set, it is water to Sly (UpdatePlayerWaterContact)
    HazardReturnPoints returnPoints; // where Sly is put back
};

typedef char check_LiquidVolume[sizeof(LiquidVolume) == 0x6B0 ? 1 : -1];

void InitLiquidVolume(LiquidVolume* self);
void StartLiquidVolume(LiquidVolume* self);
void GetLiquidFlowAtPoint(LiquidVolume* self, Vec4* point, Vec4* outVelocity, Vec4* outSpin);
void SettleLiquidFloaters(World* world, ColliderAttachment** head);
void UpdateLiquidVolume(LiquidVolume* self, f32 dt);
void ApplyLiquidToFloater(LiquidVolume* self, ColliderAttachment* link, f32 dt);
void HandleLiquidVolumeNotification(LiquidVolume* self, s32 kind, void* arg);
void RegisterLiquidVolumeGroup(LiquidVolume* self);
f32 MeasureLiquidImmersion(LiquidVolume* self, Collider* collider, Vec4* outPoint, Vec4* outNormal);
void UpdateLiquidVolumeBounds(LiquidVolume* self);
s32 PrepareLiquidVolumeHit(LiquidVolume* self, BodyContact* contact, HitRequest* hit);
HazardReturnPoints* GetLiquidVolumeReturnPoints(LiquidVolume* self);
void ClearLiquidVolumeReturnPoints(LiquidVolume* self);

#endif
