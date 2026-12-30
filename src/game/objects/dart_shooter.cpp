// SPDX-License-Identifier: CC0-1.0
// The dart shooter (DartShooter, breakable.h): whom it aims at, and how it loads and fires the world's darts.
#include "common.h"
#include "player/barrel.h"
#include "objects/object_motion.h"
#include "system/game_clock.h"
#include "objects/dart.h"
#include "objects/dart_shooter.h"
#include "effects/effect_spawner.h"
#include "objects/class_id.h"
#include "objects/breakable.h"
#include "objects/object_link.h"
#include "system/list_walk.h"
#include "animation/pose_source.h"
#include "world/world.h"
#include "player/player.h"
#include "objects/base_object.h"
#include "physics/collider.h"
#include "objects/object_finder.h"
#include "animation/lookat.h"
#include "math/matrix.h"
#include "system/linked_list.h"
#include "objects/placed_object.h"
#include "objects/object_class.h"
#include "animation/state_machine.h"
#include "player/sneak_targets.h"
#include "world/global_tables.h"
#include "math/math_constants.h"
#include "objects/rat.h"
#include "world/level_data_ids.h"

#define DART_RAT_AIM_HEIGHT 15.0f       // how far above a rat it aims

void InitDartShooter(DartShooter* self)
{
    InitStrikeBreakable(self);
    self->templateDartId = OBJECT_ID_NONE;
}

// When the shooter starts back to rest its launcher returns to its place or, if the shooter is broken, its
// walker is destroyed.
void HandleDartShooterNotification(DartShooter* self, s32 kind, void* arg)
{
    s32 key;

    HandlePlacedObjectNotification(self, kind, arg);
    if (kind == OBJECT_NOTIFY_WALKER_EDGE_STARTED && arg == self->walker) {
        GetStateWalkerTargetKey(self->walker, &key);
        if (key == DART_SHOOTER_KEY_IDLE) {
            if (self->broken != 0) {
                DestroyStateWalker(self->walker);
                self->walker = NULL;
            } else {
                self->launcher->targetAimSource->hold = 1;
                self->launcher->targetAimSource->hasTarget = 0;
                self->launcher->descriptor()->setPosition(self->launcher, &self->launcher->initialPos);
                self->launcher->descriptor()->setRotation(self->launcher, &self->launcher->initialRot);
                self->launcherMount->descriptor()->setRotation(self->launcherMount, &self->launcherMount->initialRot);
            }
        }
    }
}

// Looks up the rats the shooter watches.
void PostLoadDartShooter(DartShooter* self)
{
    PostLoadPlacedObject(self);
    for (s32 i = 0; i < self->ratIdCount; i++) {
        BaseObject* rat = FindNearestObjectById(self->world, self->ratIds[i], self);
        if (rat && IsObjectOfKind(rat, CLASS_RAT)) {
            self->rats[self->ratCount++] = (Rat*)rat;
        }
    }
}

// Aims the shooter at Sly's rig. Queued by StartDartShooter, to run once Sly is in the world.
void TargetPlayerWithDartShooter(DartShooter* self)
{
    if (g_player) {
        self->playerRig = g_player->bodyRoot;
    }
}

// Puts the shooter's darts in the world's queue: its own dart and dartCount - 1 copies.
void StartDartShooter(DartShooter* self)
{
    StartBreakable(self);
    ResolveObjectLinks(self, ARRAY_COUNT(g_dartShooterLinks), g_dartShooterLinks);
    self->launcher->targetAimSource->hold = 1;
    PlacedObject* original = (PlacedObject*)FindDescendantById(self->world, self->templateDartId, self);
    self->heldPos = original->initialPos;
    self->heldRot = original->initialRot;
    self->heldParent = original->parent;
    for (s32 made = 1; made < self->dartCount; made++) {
        BaseObject* copy = CreateObjectCopy(original, original->world, NULL);
        if (copy->desc->postLoad) {
            copy->desc->postLoad(copy);
        }
        copy->desc->start(copy);
        copy->desc->removeFromParent(copy);
    }
    original->desc->reparent(original, NULL);
    original->desc->removeFromParent(original);
    AppendQueuedCall(self->world, (QueuedCallFn)TargetPlayerWithDartShooter, self, 0, 0);
    self->walker = CreateStateWalker(self->stateGraph, self, DART_SHOOTER_KEY_IDLE, ANIMATION_PLAYER_FOLLOW_CURVES);
}

// Picks what the shooter does next each time its walker comes to rest. Sly, when in range, comes before
// the rats.
void UpdateDartShooter(DartShooter* self, f32 dt)
{
    s32 current;
    s32 next;
    UpdateBreakable(self, dt);
    if (self->broken != 0 || !self->playerRig || !self->walker) {
        return;
    }
    GetStateWalkerCurrentKey(self->walker, &current);
    GetStateWalkerTargetKey(self->walker, &next);
    if (next == STATE_WALKER_KEY_NONE) {
        next = current;
    }
    if (current != next) {
        return;
    }
    switch (current) {
    case DART_SHOOTER_KEY_IDLE:
        if (self->playerInRange != 0) {
            next = DART_SHOOTER_KEY_AIM_AT_SLY;
        } else if (self->ratsInRangeCount > 0) {
            next = DART_SHOOTER_KEY_AIM_AT_RAT;
        }
        break;
    case DART_SHOOTER_KEY_AIM_AT_SLY:
        if (self->playerInRange != 0) {
            UpdateDartShooterAim(self, &next);
        } else if (self->ratsInRangeCount > 0) {
            next = DART_SHOOTER_KEY_AIM_AT_RAT;
        } else {
            next = DART_SHOOTER_KEY_IDLE;
        }
        break;
    case DART_SHOOTER_KEY_AIM_AT_RAT:
        if (self->playerInRange != 0) {
            next = DART_SHOOTER_KEY_AIM_AT_SLY;
        } else if (self->ratsInRangeCount > 0) {
            UpdateDartShooterAim(self, &next);
        } else {
            next = DART_SHOOTER_KEY_IDLE;
        }
        break;
    case DART_SHOOTER_KEY_FIRE_AT_SLY:
        FireHeldDart(self);
        next = DART_SHOOTER_KEY_AIM_AT_SLY;
        break;
    case DART_SHOOTER_KEY_FIRE_AT_RAT:
        FireHeldDart(self);
        next = DART_SHOOTER_KEY_AIM_AT_RAT;
        break;
    }
    if (next != current) {
        SetDartShooterKey(self, next);
    }
}

// The contact filter: returns 1 for the shooter's own darts, which it does not touch.
s32 TestDartShooterIgnoresContact(DartShooter* self, Collider* other)
{
    if (IsObjectOfKind(other, CLASS_DART) && ((Dart*)other)->shooter == self) {
        return 1;
    }
    return TestCollidersIgnoreContact(self, other);
}

// Breaks the shooter: its dart goes back to the queue, and it closes and stops aiming.
void BreakDartShooter(DartShooter* self)
{
    s32 key;

    if (self->heldDart) {
        self->heldDart->desc->reparent(self->heldDart, NULL);
        self->heldDart->desc->removeFromParent(self->heldDart);
    }
    if (self->walker) {
        TeleportStateWalker(self->walker, DART_SHOOTER_KEY_IDLE);
        GetStateWalkerCurrentKey(self->walker, &key);
        if (key == DART_SHOOTER_KEY_IDLE) {
            DestroyStateWalker(self->walker);
            self->walker = NULL;
        }
    }
    TargetAimPoseSource* aim = self->launcher->targetAimSource;
    aim->vt->release(aim, RELEASE_CONSTRAIN_ALL);
    BreakOpen(self);
}

// Sends the shooter's walker to a key. A shooter that starts to aim may fire at once; one that
// has just fired waits out its delay.
void SetDartShooterKey(DartShooter* self, s32 key)
{
    s32 current;

    GetStateWalkerTargetKey(self->walker, &current);
    if (current == STATE_WALKER_KEY_NONE) {
        GetStateWalkerCurrentKey(self->walker, &current);
    }
    if (key == current) {
        return;
    }
    if (current == DART_SHOOTER_KEY_IDLE) {
        self->launcher->targetAimSource->hold = 0;
    }
    switch (key) {
    case DART_SHOOTER_KEY_AIM_AT_SLY:
    case DART_SHOOTER_KEY_AIM_AT_RAT:
        self->launcher->targetAimSource->hasTarget = (key == DART_SHOOTER_KEY_AIM_AT_RAT);
        if (current != DART_SHOOTER_KEY_FIRE_AT_SLY && current != DART_SHOOTER_KEY_FIRE_AT_RAT) {
            self->lastAcquireTime = 0.0f;
        }
        break;
    }
    SetStateWalkerTarget(self->walker, key);
}

// Keeps aiming at Sly or at a rat in range, and turns *key to the matching firing key once the delay
// between darts is over and one is loaded.
void UpdateDartShooterAim(DartShooter* self, s32* key)
{
    if (*key == DART_SHOOTER_KEY_AIM_AT_SLY) {
        self->launcher->targetAimSource->hasTarget = 0;
        if (self->fireDelay < g_gameClock.time - self->lastAcquireTime && AcquireDart(self)) {
            *key = DART_SHOOTER_KEY_FIRE_AT_SLY;
        }
        return;
    }
    if (!self->targetRat || !IsObjectAttached(self->targetRat)
        || self->targetRat->state == RAT_STATE_CAUGHT || self->targetRat->state == RAT_STATE_HIDDEN) {
        self->targetRat = FindRatInRange(self);
    }
    if (!self->targetRat) {
        return;
    }
    AssignAimTarget(self->launcher->targetAimSource, self->targetRat, &g_zeroVector);
    if (self->fireDelay < g_gameClock.time - self->lastAcquireTime && AcquireDart(self)) {
        *key = DART_SHOOTER_KEY_FIRE_AT_RAT;
    }
}

// Loads the first free dart. When none is free it fades the one stuck longest, to load it once it has gone. Returns
// whether a dart is loaded.
s32 AcquireDart(DartShooter* self)
{
    if (self->heldDart) {
        return 1;
    }
    if (self->fadingDart && self->fadingDart->state != DART_STATE_FADING) {
        self->fadingDart = NULL;
    }
    if (IsListEmpty(&self->world->darts) || self->fadingDart) {
        FreeEarliestStuckDart(self);
        return 0;
    }
    Dart* dart = (Dart*)self->world->darts.head;
    dart->shooter = self;
    dart->desc->addToParent(dart);
    dart->desc->reparent(dart, self->heldParent);
    SetColliderAnchors(dart, ANCHOR_LOCKED, NULL, ANCHOR_LOCKED, NULL);
    dart->descriptor()->setPosition(dart, &self->heldPos);
    dart->descriptor()->setRotation(dart, &self->heldRot);
    StopObject(dart);
    SetDartState(dart, DART_STATE_HELD);
    self->heldDart = dart;
    self->lastAcquireTime = g_gameClock.time;
    return 1;
}

// Fires the loaded dart at Sly or the rat aimed at, ahead by as far as the target moves while the dart flies.
void FireHeldDart(DartShooter* self)
{
    Vec4 aimPoint;
    Vec4 toAim;
    Vec4 targetVelocity;
    Vec4 lead;
    Vec4 velocity;
    Mat3 facing;
    PlacedObject* target;
    f32 height;
    if (self->targetRat && self->launcher->targetAimSource->hasTarget != 0) {
        if (!IsObjectAttached(self->targetRat) || self->targetRat->state == RAT_STATE_CAUGHT
            || self->targetRat->state == RAT_STATE_HIDDEN) {
            self->targetRat = NULL;
            return;
        }
        target = self->targetRat;
        height = DART_RAT_AIM_HEIGHT;
    } else {
        target = self->playerRig;
        height = self->fireHeight;
    }
    Dart* dart = self->heldDart;
    self->targetRat = NULL;
    self->heldDart = NULL;
    dart->desc->reparent(dart, NULL);
    SetColliderAnchors(dart, ANCHOR_FREE, NULL, ANCHOR_FREE, NULL);
    if (dart->restPoseSource) {
        dart->restPoseSource->vt->release(dart->restPoseSource, RELEASE_CONSTRAIN_ALL);
    }
    aimPoint = target->worldPos;
    aimPoint.z += height;
    Vu0::Q(toAim) = Vu0::Sub(Vu0::Q(aimPoint), Vu0::Q(dart->worldPos));
    BuildBasisFromX(&toAim, &facing);
    dart->descriptor()->setRotation(dart, &facing);
    dart->flightTime = Vu0::ToFpuFloat(Vu0::Length(Vu0::Q(toAim))) / dart->flightSpeed;
    TransformDirectionBetweenFrames(target->root, NULL, &target->root->velocity, &targetVelocity);
    Vu0::Q(lead) = Vu0::MulX(Vu0::Q(targetVelocity), Vu0::LoadScalar(dart->flightTime));
    Vu0::Q(aimPoint) = Vu0::Add(Vu0::Q(aimPoint), Vu0::Q(lead));
    Vu0::Q(toAim) = Vu0::Sub(Vu0::Q(aimPoint), Vu0::Q(dart->worldPos));
    dart->flightTime = Vu0::ToFpuFloat(Vu0::Length(Vu0::Q(toAim))) / dart->flightSpeed;
    Vu0::Q(toAim) = Vu0::Normalize(Vu0::Q(toAim));
    Vu0::Q(velocity) = Vu0::MulX(Vu0::Q(toAim), Vu0::LoadScalar(dart->flightSpeed));
    dart->descriptor()->setVelocity(dart, &velocity);
    SetDartState(dart, DART_STATE_FLYING);
    dart->flightTarget = target;
    dart->aimHeight = height;
    SpawnSmokePuff(&dart->worldPos, dart->fireEffectPercent);
    void* args[1] = { &dart };
    TriggerScriptEvent(self, SCRIPT_EVENT_LAUNCHED, 1, args);
}

// Fades the dart that has been stuck in a barrel longest, for the shooter to load.
void FreeEarliestStuckDart(DartShooter* self)
{
    if (self->fadingDart) {
        return;
    }
    Dart* earliest = NULL;
    f32 earliestTime = F32_MAX;
    SimpleListWalk<Barrel> walk;
    for (Barrel* barrel = walk.First(&g_barrelList); barrel; barrel = walk.Next(barrel->listLink.next)) {
        Dart* candidate = FindEarliestDartInBarrel(barrel);
        if (candidate && candidate->stateStart < earliestTime) {
            earliest = candidate;
            earliestTime = candidate->stateStart;
        }
    }
    if (earliest) {
        SetDartState(earliest, DART_STATE_FADING);
        self->fadingDart = earliest;
    }
}

// Returns the first rat in range that can be shot at, or null.
Rat* FindRatInRange(DartShooter* self)
{
    for (s32 i = 0; i < self->ratsInRangeCount; i++) {
        Rat* rat = self->ratsInRange[i];
        if (IsObjectAttached(rat) && rat->state != RAT_STATE_CAUGHT && rat->state != RAT_STATE_HIDDEN) {
            return rat;
        }
    }
    return NULL;
}

// Adds a rat, by its id, to those the shooter watches.
void AddDartShooterRatId(DartShooter* self, s32 ratId)
{
    if (self->ratIdCount < ARRAY_COUNT(self->ratIds)) {
        self->ratIds[self->ratIdCount++] = ratId;
    }
}

// Forgets who is in range, before the script reports it again.
void ClearDartShooterRange(DartShooter* self)
{
    self->ratsInRangeCount = 0;
    self->playerInRange = 0;
}

// Whether an object is one of the rats the shooter watches.
static inline s32 IsWatchedRat(DartShooter* self, BaseObject* object)
{
    s32 found = 0;
    for (s32 i = 0; i < self->ratCount; i++) {
        if (self->rats[i] == object) {
            found = 1;
            break;
        }
    }
    return found;
}

// Notes Sly or one of the watched rats as in range.
void NoteObjectInDartShooterRange(DartShooter* self, BaseObject* object)
{
    if (IsObjectOfKind(object, CLASS_PLAYER)) {
        self->playerInRange = 1;
        return;
    }
    if (IsObjectOfKind(object, CLASS_RAT) && IsWatchedRat(self, object)
        && self->ratsInRangeCount < ARRAY_COUNT(self->ratsInRange)) {
        self->ratsInRange[self->ratsInRangeCount++] = (Rat*)object;
    }
}

ObjectLink g_dartShooterLinks[3] = {
    { OBJECT_LINK_NO_START, DART_SHOOTER_LAUNCHER_ID, offsetof(DartShooter, launcher) },
    { OBJECT_LINK_NO_START, DART_SHOOTER_MOUNT_ID, offsetof(DartShooter, launcherMount) },
    { 0, DART_SHOOTER_GRAPH_ID, offsetof(DartShooter, stateGraph) },
};
