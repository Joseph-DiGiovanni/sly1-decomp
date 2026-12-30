// SPDX-License-Identifier: CC0-1.0
// The dart (Dart, dart.h) that the dart shooters fire: its flight, and what it does to what it strikes.
#include "common.h"
#include "player/barrel.h"
#include "characters/knockback.h"
#include "objects/object_motion.h"
#include "system/game_clock.h"
#include "characters/hit_kind.h"
#include "player/player_state.h"
#include "objects/dart.h"
#include "effects/effect_spawner.h"
#include "effects/triggered_effect.h"
#include "objects/class_id.h"
#include "objects/object_event.h"
#include "objects/object_link.h"
#include "world/world.h"
#include "player/player.h"
#include "objects/base_object.h"
#include "physics/collider.h"
#include "math/matrix.h"
#include "system/pad_input.h"
#include "player/explosive_hat.h"
#include "system/linked_list.h"
#include "objects/placed_object.h"
#include "animation/animation.h"
#include "objects/object_class.h"
#include "player/sneak_targets.h"
#include "world/global_tables.h"
#include "audio/sound_effect.h"
#include "audio/sound_effect_id.h"
#include "math/scalar_math.h"
#include "math/normalize.h"
#include "world/level_data_ids.h"
#include "system/rumble.h"

#define DART_MAX_LEAD_TIME 0.25f        // how far ahead in time a dart aims at most
#define DART_STUCK_PAD_SECONDS 0.25f    // how long the pad rumbles as a dart sticks in Sly's barrel

void InitDart(Dart* self)
{
    InitCollider(self);
    SetDartState(self, DART_STATE_NONE);
}

// Takes the dart out of the queue. Under a barrel it is stuck there, so nothing touches it.
void RegisterDart(Dart* self)
{
    RegisterCollider(self);
    if (IsInList(&self->world->darts, self)) {
        RemoveFromList(&self->world->darts, self);
    }
    if (self->parent && IsObjectOfKind(self->parent, CLASS_BARREL)) {
        self->partUntouchable = 1;
    } else {
        self->partUntouchable = 0;
    }
}

// A dart that leaves the world goes back to the queue.
void ReturnDartToQueue(Dart* self)
{
    RemoveObjectFromParentList(self);
    AppendToList(&self->world->darts, self);
    SetDartState(self, DART_STATE_FREE);
}

// Copies the dart, keeping its own link in the queue.
void CopyDart(Dart* self, Dart* src)
{
    ListLink link = self->dartLink;
    CopyCollider(self, src);
    self->dartLink = link;
}

void LoadDart(Dart* self, BufferedStream* stream)
{
    LoadCollider(self, stream);
    FindOrGroupTriggeredEffects(&self->landEffect, self);
}

void HandleDartNotification(Dart* self, s32 kind, void* arg)
{
    HandlePlacedObjectNotification(self, kind, arg);
    if (kind == OBJECT_NOTIFY_ANIMATION_STOPPED && arg == self->landingPlayer) {
        self->landingPlayer = NULL;
        SetDartState(self, DART_STATE_LANDED);
    }
}

void StartDart(Dart* self)
{
    StartPlacedObject(self);
    ResolveObjectLinks(self, ARRAY_COUNT(g_dartLinks), g_dartLinks);
}

void UpdateDart(Dart* self, f32 dt)
{
    UpdateCollider(self, dt);
    switch (self->state) {
    case DART_STATE_FREE:
    case DART_STATE_HELD:
    case DART_STATE_SETTLING:
    case DART_STATE_FADING:
        break;
    case DART_STATE_FLYING:
        UpdateFlyingDart(self, dt);
        break;
    case DART_STATE_LANDED:
        if (self->fadeDelay < g_gameClock.time - self->stateStart
            && (!g_player || self->parent != g_player->barrel)) {
            SetDartState(self, DART_STATE_FADING);
        }
        break;
    }
}

void SetDartState(Dart* self, s32 state)
{
    if (self->state == state) {
        return;
    }
    if (self->state == DART_STATE_FLYING) {
        self->flightTarget = NULL;
        self->flightTime = 0.0f;
        self->aimHeight = 0.0f;
        self->shooter = NULL;
    }
    self->state = state;
    self->stateStart = g_gameClock.time;
    if (state == DART_STATE_FADING) {
        FadeOutPlacedObject(self, self->fadeOutTime);
    }
}

// The hit callback of a dart: throws whoever it strikes up and along its flight.
void KnockBackFromDart(PlacedObject* dart, PlacedObject* receiver)
{
    Vec4 away = dart->velocity;
    FlattenDirection(away, g_unitXVector);
    Vec4 push;
    Vu0::Q(push) = Vu0::MulXSum(Vu0::Q(away), Vu0::LoadScalar(g_dartKnockbackSpeed),
                                Vu0::Q(g_unitZVector), Vu0::LoadScalar(g_dartKnockbackLift));
    KnockBackObject(receiver, &push);
}

// Sticks the dart in a barrel.
static inline void StickDartInBarrel(Dart* self, Barrel* barrel)
{
    PlaySoundEffect(SOUND_EFFECT_DART_STICK);
    if (g_player && g_player->barrel == barrel) {
        StartPadRecordPattern(&g_padRecord, PAD_PATTERN_INDEX_DART_STUCK, DART_STUCK_PAD_SECONDS);
    }
    // A full barrel loses its oldest dart.
    if (CountDartsInBarrel(barrel) >= barrel->maxDarts) {
        Dart* oldest = FindEarliestDartInBarrel(barrel);
        if (oldest) {
            SetDartState(oldest, DART_STATE_FADING);
        }
    }
    self->desc->reparent(self, barrel);
    StopObject(self);
    SetColliderAnchors(self, ANCHOR_LOCKED, NULL, ANCHOR_LOCKED, NULL);
    SetDartState(self, DART_STATE_LANDED);
    if (self->landingClip) {
        CreateAnimationPlayerForObject(self->landingClip, self, 0.0f, 1.0f, 0, &self->landingPlayer);
        if (self->landingPlayer) {
            SetDartState(self, DART_STATE_SETTLING);
        }
    }
}

// Takes the dart out of the world where it struck something, with its effects.
static inline void RemoveStruckDart(Dart* self)
{
    PlaySoundEffect(SOUND_EFFECT_DART_LAND);
    if (self->landEffect) {
        TriggerEffectAtPoint(self->landEffect, &self->worldPos);
    } else {
        SpawnSmokePuff(&self->worldPos, self->landEffectPercent);
    }
    self->desc->reparent(self, NULL);
    self->desc->removeFromParent(self);
}

// Steers the dart at its target, or deals with what it touched. It hits Sly unless he is in a barrel, sticks in a
// barrel, knocks out a dart already stuck there and flies on, and strikes anything else. While Sly is hurt it
// does not steer.
void UpdateFlyingDart(Dart* self, f32 dt)
{
    Collider* touched = FindContactingPart(self);
    if (touched) {
        s32 lands = 1;
        if (touched == g_player && (g_player->state != PLAYER_STATE_CONTEXT
                                    || g_player->contextMode != PLAYER_CONTEXT_MODE_BARREL)) {
            HitRequest request;
            InitHitRequest(&request, HIT_KIND_KNOCKBACK, self);
            request.onHit = (HitReactionFn)KnockBackFromDart;
            g_player->descriptor()->applyHit(g_player, &request);
        } else if (IsObjectOfKind(touched, CLASS_BARREL)) {
            StickDartInBarrel(self, (Barrel*)touched);
            lands = 0;
        } else if (IsObjectOfKind(touched, CLASS_DART)) {
            switch (((Dart*)touched)->state) {
            case DART_STATE_FREE:
            case DART_STATE_HELD:
            case DART_STATE_FLYING:
                break;
            case DART_STATE_SETTLING:
            case DART_STATE_LANDED:
            case DART_STATE_FADING:
                lands = 0;
                touched->desc->reparent(touched, NULL);
                touched->desc->removeFromParent(touched);
                break;
            }
        } else {
            ObjectEvent event;
            event.Clear();
            event.target = touched;
            event.pos = self->worldPos;
            event.velocity = self->velocity;
            event.source = self;
            DeliverObjectEvent(&event, 0, NULL);
        }
        if (lands) {
            RemoveStruckDart(self);
        }
        return;
    }
    if (g_player && g_player->state == PLAYER_STATE_HURT) {
        return;
    }
    // Fly at where the target will be when the dart gets there.
    Vec4 aimPoint = self->flightTarget->worldPos;
    Vec4 velocity;
    Mat3 facing;
    aimPoint.z += self->aimHeight;
    f32 leadTime = ClampBetween(Vu0::Distance(aimPoint, self->worldPos) / self->flightSpeed, 0.0f, DART_MAX_LEAD_TIME);
    ComputeObjectFrameAhead(self->flightTarget, NULL, leadTime, &aimPoint, NULL, NULL, NULL);
    aimPoint.z += self->aimHeight;
    u128 speed = Vu0::LoadScalar(self->flightSpeed);
    Vu0::Set(velocity, Vu0::MulX(Vu0::NormalizeOr(Vu0::Sub(Vu0::Vec::Of(aimPoint), Vu0::Vec::Of(self->worldPos)),
                                                  Vu0::Vec::Of(g_zeroVector)).q, speed));
    self->descriptor()->setVelocity(self, &velocity);
    BuildBasisFromX(&velocity, &facing);
    self->descriptor()->setRotation(self, &facing);
}

ObjectLink g_dartLinks[1] = { { OBJECT_LINK_OPTIONAL, DART_LANDING_CLIP, offsetof(Dart, landingClip) } };
f32 g_dartKnockbackSpeed = 500.0f;
f32 g_dartKnockbackLift = 800.0f;
