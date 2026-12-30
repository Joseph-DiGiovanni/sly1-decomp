// SPDX-License-Identifier: CC0-1.0
// The robo-falcon that flies a path and dives at Sly (RoboFalcon, breakable.h).
#include "common.h"
#include "objects/object_motion.h"
#include "world/current_level.h"
#include "characters/hit_kind.h"
#include "vu0.h"
#include "system/list_iter.h"
#include "characters/hit_request.h"
#include "objects/turret.h"
#include "objects/path_curve_object.h"
#include "objects/breakable.h"
#include "objects/object_link.h"
#include "world/game_progress.h"
#include "fpu.h"
#include "physics/collider.h"
#include "math/ramp_profile.h"
#include "objects/path_curve.h"
#include "system/list_walk.h"
#include "animation/anim_curve.h"
#include "objects/class_id.h"
#include "objects/base_object.h"
#include "effects/triggered_effect.h"
#include "system/heap.h"
#include "math/matrix.h"
#include "objects/placed_object.h"
#include "objects/object_class.h"
#include "animation/state_machine.h"
#include "player/controllable.h"
#include "math/math_helpers.h"
#include "math/scalar_math.h"
#include "world/level_data_ids.h"

ObjectLink g_roboFalconLinks[] = {
    { 0, ROBO_FALCON_GRAPH_ID, offsetof(RoboFalcon, stateGraph) },
    { OBJECT_LINK_SEARCH_UNATTACHED, ROBO_FALCON_IMPACT_EFFECT_ID, offsetof(RoboFalcon, impactEffect) },
};
// How long before its end the run turns into a dive.
f32 g_roboFalconNearEndTime = 2.5f;
f32 g_roboFalconHitRange = 300.0f;
RampProfile g_roboFalconRotationRamp = { 20.0f, 0.0f, 0.5f, 0.0f };

// How many keys its distance curve has room for, one for each node of its path.
#define ROBO_FALCON_KEY_CAPACITY 128
// How far to each side of a node its path's direction is sampled, to find how sharply it bends there.
#define ROBO_FALCON_BEND_PROBE 0.5f
// How far past the path's end its ramp ends, so that it still has speed at the end.
#define ROBO_FALCON_RAMP_OVERSHOOT 100.0f

void InitRoboFalcon(RoboFalcon* self)
{
    InitStrikeBreakable(self);
    self->travelDuration = 10.0f;
    self->timeScale = 1.0f;
    self->ramp.maxAccel = 3000.0f;
    self->ramp.ramp.maxSpeed = 1000.0f;
    self->ramp.ramp.endSpeed = 0.0f;
    self->ramp.ramp.rampTime = 0.5f;
}

void StartRoboFalcon(RoboFalcon* self)
{
    StartBreakable(self);
    ResolveObjectLinks(self, ARRAY_COUNT(g_roboFalconLinks), g_roboFalconLinks);
    self->walker = CreateStateWalker(self->stateGraph, self, ROBO_FALCON_KEY_START, 0);
    self->distanceCurve = (HermiteScalarCurve*)CreateScalarCurve(SCALAR_CURVE_KIND_HERMITE);
    self->distanceCurve->count = 0;
    self->distanceCurve->keys
        = (HermiteScalarKey*)AllocateFrontMemory(ROBO_FALCON_KEY_CAPACITY * sizeof(HermiteScalarKey));
}

// Flies on along the path. Once it is near Sly in its dive, or at the path's end, it hits him and is gone.
void UpdateRoboFalcon(RoboFalcon* self, f32 dt)
{
    UpdateBreakable(self, dt);
    if (self->distanceCurve) {
        // It dives at Sly, not at the turret he fires from.
        Controllable* target = GetActiveControllable();
        if (IsObjectOfKind(target, CLASS_TURRET)) {
            target = ((Turret*)target)->covered;
        }
        self->travelTime = ClampBetween(self->travelTime + dt * self->timeScale, 0.0f, self->travelDuration);
        s32 key;
        GetStateWalkerTargetKey(self->walker, &key);
        if (key == STATE_WALKER_KEY_NONE) {
            GetStateWalkerCurrentKey(self->walker, &key);
        }
        s32 done = (key == ROBO_FALCON_KEY_NEAR_END && target
                    && Vu0::Distance(self->worldPos, target->worldPos) < g_roboFalconHitRange)
            || self->travelTime >= self->travelDuration;
        if (done) {
            // Bug: the target may be null, which only the range test above allows for. IsObjectOfKind above reads
            // through a null active controllable, and at the path's end so does this call through a null target.
            HitControllable(target, GetCurrentLevelId() == LEVEL_A_TEMPORARY_TRUCE ? HIT_KIND_BURN : HIT_KIND_KNOCKBACK,
                            self);
            TriggerEffect(self->impactEffect);
            self->desc->removeFromParent(self);
            TriggerScriptEvent(self, SCRIPT_EVENT_ACTIVATED, 0, NULL);
            return;
        }
        if (self->walker && self->travelDuration - self->travelTime < g_roboFalconNearEndTime) {
            SetStateWalkerTarget(self->walker, ROBO_FALCON_KEY_NEAR_END);
        }
    }
    ResetRootRestFrames(self);
}

// Moves the falcon to its place on the path, facing along it and banked into its turns.
void MoveRoboFalcon(RoboFalcon* self, f32 dt, s32 parentMoved)
{
    if (self->distanceCurve) {
        Vec4 pos;
        Vec4 dir;
        Vec4 vel;
        f32 distance;
        f32 speed;
        self->distanceCurve->vt->evaluate(self->distanceCurve, self, self->travelTime, self->timeScale, 0,
                                          &distance, &speed);
        SAMPLE_CURVE_AT_LENGTH(self->path->curve, distance, &pos, &dir);
        Vu0::Q(vel) = Vu0::MulX(Vu0::Q(dir), Vu0::LoadScalar(speed));
        Vec4 upHint;
        Mat3 basis;
        TransformStateToAncestorFrame(self->path->parent, NULL, &pos, NULL, &vel, NULL);
        Vu0::Set(upHint, Vu0::MulXSum(Vu0::Q(self->gravity), Vu0::Scalar(-1.0f),
                                      Vu0::Sub(Vu0::Q(vel), Vu0::Q(self->velocity)), Vu0::Scalar(1.0f / dt)));
        BuildBasisFromXAndZHint(&vel, &upHint, &basis);
        self->pos = pos;
        self->velocity = vel;
        ApproachRotationWithRamp(&self->rot, &basis, &g_roboFalconRotationRamp.ramp, dt, &self->rot, &self->spin);
    }
    MoveChildrenOfObject(self, dt, parentMoved);
}

// Sends the falcon along a path in the given time: slower where the path bends and, by its ramp, toward
// the end.
// Bug: a path of more than ROBO_FALCON_KEY_CAPACITY nodes writes past the end of the keys.
void SetRoboFalconPath(RoboFalcon* self, PathCurveObject* path, f32 duration)
{
    Vec4 before;
    Vec4 after;
    s32 i;
    PushBackMemoryMark();
    self->path = path;
    self->travelDuration = duration;
    PathCurve* curve = path->curve;
    f32 totalLength = curve->vt->endLength(curve);
    s32 nodeCount = curve->count;
    HermiteScalarKey* keys = self->distanceCurve->keys;
    self->distanceCurve->count = nodeCount;
    f32* speeds = (f32*)AllocateBackMemory(nodeCount * sizeof(f32));
    for (i = 0; i < nodeCount; i++) {
        SAMPLE_CURVE_AT_LENGTH(curve, curve->lengths[i] - ROBO_FALCON_BEND_PROBE, NULL, &before);
        SAMPLE_CURVE_AT_LENGTH(curve, curve->lengths[i] + ROBO_FALCON_BEND_PROBE, NULL, &after);
        f32 bend = Vu0::Distance(before, after);
        speeds[i] = Fpu::Sqrt(self->ramp.maxAccel / bend);
        // A step of no time only gives the ramp's speed there.
        f32 rampSpeed;
        ApproachValueWithRamp(curve->lengths[i], totalLength + ROBO_FALCON_RAMP_OVERSHOOT, 0.0f, &self->ramp.ramp,
                              &rampSpeed);
        speeds[i] = MinF(rampSpeed, speeds[i]);
    }
    HermiteScalarKey* key;
    for (i = 0; i < nodeCount; i++) {
        key = &keys[i];
        key->value = curve->lengths[i];
        if (i == 0) {
            key->time = 0.0f;
        } else {
            key->time = key[-1].time + (key->value - key[-1].value) * 2.0f / (speeds[i] + speeds[i - 1]);
        }
        key->inTangentType = SCALAR_KEY_TANGENT_SMOOTH;
        key->inSlope = speeds[i];
    }
    // Scale the time the run takes at those speeds, the last key's, to the duration.
    f32 scale = duration / key->time;
    for (i = 0; i < nodeCount; i++) {
        key = &keys[i];
        key->time *= scale;
        key->inSlope /= scale;
    }
    for (i = 0; i < nodeCount; i++) {
        key = &keys[i];
        key->outTangentType = SCALAR_KEY_TANGENT_SMOOTH;
        key->outSlope = key->inSlope;
    }
    self->travelTime = 0.0f;
    TeleportStateWalker(self->walker, ROBO_FALCON_KEY_START);
    PopBackMemoryMark();
}
