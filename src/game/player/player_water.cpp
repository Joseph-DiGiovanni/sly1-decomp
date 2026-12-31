// SPDX-License-Identifier: CC0-1.0
// Sly in water: falling or wading in too deep, floating in it, and the splashes his hands, feet and cane make.
#include "common.h"
#include "animation/oscillator.h"
#include "system/game_clock.h"
#include "characters/hit_kind.h"
#include "player/player_state.h"
#include "effects/effect.h"
#include "player/player.h"
#include "objects/class_id.h"
#include "objects/placed_object.h"
#include "physics/collider.h"
#include "system/block_copy.h"
#include "world/transform_object.h"
#include "player/player_water.h"
#include "player/explosive_hat.h"
#include "objects/object_class.h"
#include "math/math_helpers.h"
#include "objects/liquid_volume.h"
#include "physics/bsp_tree.h"
#include "world/global_tables.h"
#include "effects/effect_spawner.h"
#include "effects/triggered_effect.h"
#include "objects/object_message.h"
#include "math/scalar_math.h"

// The least time between two splashes of an emitter.
#define SPLASH_MIN_INTERVAL 0.05f

// How fast Sly hops up out of the water, or out of any other hit he survives (RecoverPlayerFromHit), at least.
f32 g_hitRecoverHopSpeed = 650.0f;
// How far above and below Sly the surface of the water is looked for (ProbeColliderSurfaceAtPlayer).
f32 g_waterProbeTop = 100.0f;
f32 g_waterProbeBottom = -100.0f;
f32 g_waterChestHeight = 50.0f;
f32 g_swimDrag = -10.0f;
RampProfile g_swimSurfaceRamp = { 250.0f, 0.0f, 1.0f, 4500.0f };

// How much lower his chest is tested once he floats in the water.
#define FLOATING_CHEST_DROP 10.0f

// Whether Sly is up to his chest in a liquid volume that drowns him (LiquidVolume::drownsPlayer).
static inline s32 IsPlayerInDrowningWater(Player* self)
{
    if (self->liquidVolume && self->liquidVolume->drownsPlayer) {
        Vec4 chest = self->worldPos;
        Vec4 moved;
        chest.z += g_waterChestHeight;
        if (self->subState == PLAYER_SUBSTATE_WATER_SURVIVE || self->subState == PLAYER_SUBSTATE_DEATH_DROWN) {
            chest.z -= FLOATING_CHEST_DROP;
        }
        // The volume's faces do not move with its waves: take the wave back out of the point.
        if (self->liquidVolume->model.oscillatedParts) {
            ComputeOscillatorDisplacement(self->liquidVolume->model.oscillatedParts->oscillator,
                                          MIN_WAVELENGTH_FELT, &chest, NULL, &moved, NULL, NULL);
            Vu0::Q(chest) = Vu0::MulXSum(Vu0::Q(chest), Vu0::Scalar(2.0f), Vu0::Q(moved), Vu0::Scalar(-1.0f));
        }
        return FindFaceTreeNodeForPoint(&chest, self->liquidVolume->tree.nodes) != NULL;
    }
    return 0;
}

// Hits Sly with HIT_KIND_WATER once he has fallen or waded up to his chest into water that drowns him. While he is in
// it that far, his splash emitters splash as they cross its surface.
void UpdatePlayerWaterContact(Player* self)
{
    s32 inWater = IsPlayerInDrowningWater(self);
    if (inWater && (self->velocity.z < 0.0f
                    || (self->state != PLAYER_STATE_AIR && self->subState != PLAYER_SUBSTATE_TOSSED_TO_SAFETY
                        && self->subState != PLAYER_SUBSTATE_KNOCKED_BACK))) {
        HitRequest hit;
        InitHitRequest(&hit, HIT_KIND_WATER, self->liquidVolume);
        if (self->liquidVolume->descriptor()->prepareHit(self->liquidVolume, NULL, &hit)) {
            self->descriptor()->applyHit(self, &hit);
        }
    }
    Vec4 surface;
    if (!inWater || !ProbeColliderSurfaceAtPlayer(self, self->liquidVolume, &surface)) {
        return;
    }
    for (u32 i = 0; i < PLAYER_SPLASH_EMITTER_COUNT; i++) {
        SplashEmitter* splash = &self->splashEmitters[i];
        TriggeredEffect* emitter = splash->emitter;
        if (!emitter || g_gameClock.time - splash->time < SPLASH_MIN_INTERVAL) {
            continue;
        }
        TriggeredEffect* members[TRIGGERED_EFFECT_GROUP_CAPACITY];
        s32 count;
        if (IsObjectOfKind(emitter, CLASS_TRIGGERED_EFFECT_GROUP)) {
            CopyMemory(members, ((TriggeredEffectGroup*)emitter)->members, sizeof(members));
            count = ((TriggeredEffectGroup*)emitter)->count;
        } else {
            members[0] = emitter;
            count = 1;
        }
        for (s32 j = 0; j < count; j++) {
            TriggeredEffect* member = members[j];
            Vec4 now;
            Vec4 next;
            s32 crosses = 0;    // whether it passes the surface in this frame, either way
            // Bug: a member's place is taken without its group's own (ComputeTriggeredEffectFrame), so a group that is
            // moved or turned in its parent's frame splashes in the wrong place.
            GetObjectWorldPosition(member, &now);
            next = member->pos;
            TransformStateAhead(emitter->parent, NULL, g_gameClock.dt, &next, NULL, NULL, NULL);
            if (surface.z <= now.z) {
                if (next.z <= surface.z) {
                    crosses = 1;
                }
            } else if (surface.z <= next.z) {
                crosses = 1;
            }
            if (crosses) {
                ObjectMessage message;
                message.point = now;
                message.point.z = surface.z;
                message.flags = SPAWN_MESSAGE_POINT;
                // Falling effects end at the liquid.
                SpawnSettings* settings = ((EffectSource*)member)->settings;
                if (settings->output.effectMode == SPAWN_EFFECT_MODE_EFFECTS
                    && settings->output.effects.kind == EFFECT_KIND_DROPLET) {
                    message.flags |= SPAWN_MESSAGE_LINKED_OBJECT;
                    message.linkedObject = self->liquidVolume;
                }
                member->desc->receiveMessage(member, &message);
                splash->time = g_gameClock.time;
            }
        }
    }
}

// Finds the point of a collider's surface straight above or below Sly, moved with its waves. Returns 0 when
// it has none between g_waterProbeTop above and g_waterProbeBottom below him.
s32 ProbeColliderSurfaceAtPlayer(Player* self, Collider* collider, Vec4* surface)
{
    Vec4 moved;
    Vec4 wave;
    Vec4 bottom;
    Vec4 top;
    ColliderSpan span;
    if (collider->model.oscillatedParts) {
        ComputeOscillatorDisplacement(collider->model.oscillatedParts->oscillator, MIN_WAVELENGTH_FELT,
                                      &self->worldPos, NULL, &moved, NULL, NULL);
        Vu0::Q(wave) = Vu0::Sub(Vu0::Q(moved), Vu0::Q(self->worldPos));
    } else {
        wave = g_zeroVector;
    }
    Vu0::Q(top) = Vu0::Sub(Vu0::Q(self->worldPos), Vu0::Q(wave));
    bottom = top;
    top.z += g_waterProbeTop;
    bottom.z += g_waterProbeBottom;
    if (!CollectFaceTreeSpans(collider->tree.nodes, &top, &bottom, NULL, 1, &span)) {
        return 0;
    }
    Vu0::Q(*surface) = Vu0::Add(Vu0::Q(span.point[0]), Vu0::Q(wave));
    return 1;
}

// Applies a liquid's forces to Sly. While he drowns, or survives the water, he floats up to his chest in it and drifts
// with the flow. Otherwise it buoys him like any collider, but when he is launched or knocked back only once he falls.
void ApplyPlayerLiquidContact(Player* self, LiquidVolume* liquid, f32 dt)
{
    switch (self->subState) {
    case PLAYER_SUBSTATE_LAUNCHED:
    case PLAYER_SUBSTATE_KNOCKED_BACK:
        if (self->velocity.z < 0.0f) {
            ApplyColliderLiquidContact(self, liquid, dt);
        }
        return;
    case PLAYER_SUBSTATE_WATER_SURVIVE:
    case PLAYER_SUBSTATE_DEATH_DROWN: {
        Vec4 surface;
        if (!ProbeColliderSurfaceAtPlayer(self, liquid, &surface)) {
            return;
        }
        Vec4 ownMotion;
        Vec4 flowVelocity;
        Vec4 flowSpin;
        Vec4 force;
        f32 riseSpeed;
        Vu0::Q(ownMotion) = Vu0::Rotate(self->headingMatrix, Vu0::Q(self->headingVelocity));
        GetLiquidFlowAtPoint(liquid, &surface, &flowVelocity, &flowSpin);
        Vu0::Set(force, Vu0::MulX(Vu0::Sub(Vu0::Add(Vu0::Q(self->velocity), Vu0::Q(ownMotion)),
                                           Vu0::Q(flowVelocity)), Vu0::LoadScalar(g_swimDrag)));
        ApproachValueLimitingAcceleration(self->worldPos.z + g_waterChestHeight, self->velocity.z - flowVelocity.z,
                                          surface.z, dt, &g_swimSurfaceRamp, &riseSpeed);
        force.z = MaxF((riseSpeed - self->velocity.z) / dt - self->gravity.z, force.z);
        AddColliderForce(self, &force);
        return;
    }
    }
    ApplyColliderLiquidContact(self, liquid, dt);
}
