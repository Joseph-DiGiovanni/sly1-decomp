// SPDX-License-Identifier: CC0-1.0
// The triggered effects, which spawn effects, particles and a sound at a place when a message tells them to
// (triggered_effect.cpp).
#ifndef TRIGGERED_EFFECT_H
#define TRIGGERED_EFFECT_H

#include "effects/effect_spawner.h"
#include "objects/object_message.h"
#include "world/transform_object.h"
#include "math/value_range.h"

struct BaseObject;
struct BufferedStream;
struct Mat3;
struct ObjectMessage;
struct PlacedObject;
struct SpawnSettings;
struct Vec4;
struct World;
struct EffectSystem;   // effect_system.h
struct ParticleSystem; // particle_system.h
struct SoundParams;    // sound_params.h
struct TriggeredEffectGroup;

// What is spawned when something happens: other objects trigger it with a spawn message (receiveMessage,
// SpawnMessageFlag). This class spawns nothing itself.
struct TriggeredEffect : TransformObject {
    TriggeredEffectGroup* group;    // the group it is in, whose frame its place is in, or null
    u8 reserved[12];
};

#define TRIGGERED_EFFECT_GROUP_CAPACITY 8

// Several triggered effects as one: a message goes to each.
struct TriggeredEffectGroup : TriggeredEffect {
    s32 count;
    TriggeredEffect* members[TRIGGERED_EFFECT_GROUP_CAPACITY];
    u8 reserved[12];
};

// Spawn settings at a place in the world: where the curved particles of another spawner end
// (SpawnParticleParams::endSource), and the base of a burst.
struct EffectSource : TriggeredEffect {
    SpawnSettings* settings;
    s32 targetId;           // the object the points are placed in, -1 for its parent; a burst at its own place ignores it
    s32 pathCurveId;        // a path curve object whose curve the shape takes, its parent becoming the shape's target
    u8 reserved[4];
};

// A triggered effect that spawns a burst of effects or particles and plays a sound (SpawnEffectBurst).
struct EffectBurst : EffectSource {
    SoundParams* soundParams; // made on first use, null for no sound
    ValueRange countRange;  // how many are spawned, unless the message says
    s32 shownObjectId;      // SpawnEffectParams::shownObject
    s32 hitMarkId;          // SpawnEffectParams::hitMarkObject
    s32 colliderId;         // SpawnEffectParams::collider
    f32 delay;              // from the message to the burst, in seconds
    s32 keepsSystems;       // set, its bursts share the two systems below until they end
    EffectSystem* effectSystem;
    ParticleSystem* particleSystem;
    u8 reserved[8];
};

// Triggers an effect at a point.
inline void TriggerEffectAtPoint(TriggeredEffect* effect, const Vec4* point)
{
    ObjectMessage message;
    message.flags = SPAWN_MESSAGE_POINT;
    message.point = *point;
    effect->desc->receiveMessage(effect, &message);
}

// Triggers an effect at a point and in a direction.
inline void TriggerEffectAtPointAlong(TriggeredEffect* effect, const Vec4* point, const Vec4* direction)
{
    ObjectMessage message;
    message.flags = SPAWN_MESSAGE_DIRECTION | SPAWN_MESSAGE_POINT;
    message.point = *point;
    message.direction = *direction;
    effect->desc->receiveMessage(effect, &message);
}

typedef char check_TriggeredEffect[sizeof(TriggeredEffect) == 0x90 ? 1 : -1];
typedef char check_TriggeredEffectGroup[sizeof(TriggeredEffectGroup) == 0xC0 ? 1 : -1];
typedef char check_EffectSource[sizeof(EffectSource) == 0xA0 ? 1 : -1];
typedef char check_EffectBurst[sizeof(EffectBurst) == 0xD0 ? 1 : -1];

void StartTriggeredEffect(TriggeredEffect* self);
void ComputeTriggeredEffectFrame(TriggeredEffect* self, Vec4* pos, Mat3* rot);
void TriggerEffect(TriggeredEffect* self);
void TriggerEffectWithMessage(TriggeredEffect* self, s32 flags, PlacedObject* owner, Vec4* direction, Vec4* point,
                              f32 scale, f32 percent);
void ReceiveTriggeredEffectMessage(TriggeredEffect* self, ObjectMessage* message);
void LoadTriggeredEffectGroup(TriggeredEffectGroup* self, BufferedStream* stream);
void CopyTriggeredEffectGroup(TriggeredEffectGroup* self, TriggeredEffectGroup* src);
void ResolveTriggeredEffectGroupLinks(TriggeredEffectGroup* self);
void ReceiveTriggeredEffectGroupMessage(TriggeredEffectGroup* self, ObjectMessage* message);
void InitEffectSource(EffectSource* self);
void LoadEffectSource(EffectSource* self, BufferedStream* stream);
void CopyEffectSource(EffectSource* self, EffectSource* src);
void ResolveEffectSourceLinks(EffectSource* self);
void ReceiveEffectSourceMessage(EffectSource* self, ObjectMessage* message);
void AddEffectSourceSegment(EffectSource* self, s32 fromId, s32 toId, f32 radiusStart, f32 densityStart, f32 radiusEnd,
                            f32 densityEnd);
SpawnSettings* GetEffectSourceSettings(EffectSource* self, s32 forWrite);
void InitEffectBurst(EffectBurst* self);
void ResolveEffectBurstLinks(EffectBurst* self);
void HandleEffectBurstNotification(EffectBurst* self, s32 kind, BaseObject* other);
void ReceiveEffectBurstMessage(EffectBurst* self, ObjectMessage* message);
SoundParams* EnsureEffectBurstSound(EffectBurst* self);
void SpawnEffectBurst(EffectBurst* self, ObjectMessage* message);
void FindOrGroupTriggeredEffects(TriggeredEffect** out, PlacedObject* owner);
void DispatchDelayedEffectBursts(World* self);

extern ValueRange g_burstSpeedScaleRange;

#endif
