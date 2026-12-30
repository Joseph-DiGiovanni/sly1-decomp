// SPDX-License-Identifier: CC0-1.0
// The world's update each frame: the part on game time, the part on the step clock, and the brightness.
#include "common.h"
#include "system/list_walk.h"
#include "objects/base_object.h"
#include "objects/placed_object.h"
#include "player/controllable.h"
#include "world/world.h"
#include "system/game_clock.h"
#include "system/pad_record.h"
#include "render/material_animator.h"
#include "camera/camera.h"
#include "physics/collider.h"
#include "physics/contact_solver.h"
#include "effects/triggered_effect.h"
#include "objects/object_fade.h"
#include "audio/sound_system.h"
#include "physics/broadphase.h"
#include "world/activation_group.h"
#include "animation/animation.h"
#include "script/world_builtins.h"
#include "math/math_helpers.h"
#include "system/pad_input.h"
#include "world/memory_checksum.h"
#include "world/world_update.h"

// How fast the world's brightness follows its target, down and up.
RampProfile g_brightnessFallRamp = { 2.0f, 0.0f, 0.1f, 0.0f };
RampProfileHead g_brightnessRiseRamp = { 1.0f, 0.0f, 0.1f };

// Set once a pass of the code's checksum (StepMemoryChecksum) found the code changed.
s32 g_memoryChecksumFailed = 0;

// Updates a list of root objects with everything under them.
static inline void UpdateObjectTreeList(ObjectList* list, f32 dt)
{
    ListWalk walk(list);
    while (PlacedObject* root = NextInList<PlacedObject>(&walk)) {
        UpdateObjectTree(root, dt);
    }
}

// Updates a list of animation players.
static inline void UpdateAnimationPlayerList(ObjectList* list, f32 dt)
{
    ListWalk walk(list);
    while (AnimationPlayer* player = NextInList<AnimationPlayer>(&walk)) {
        UpdateAnimationPlayer(player, dt);
    }
}

// Moves a list of object fades on.
static inline void StepObjectFadeList(ObjectList* list, f32 dt)
{
    ListWalk walk(list);
    while (ObjectFade* fade = NextInList<ObjectFade>(&walk)) {
        StepObjectFade(fade, dt);
    }
}

// The part of the world's update that runs on game time and stops with it: the controlled object's
// input, the groups that wake or sleep by their distance to the camera, the awake object trees,
// the animation players and the fades, then the delayed effect bursts, the sounds and the queued calls.
void UpdateWorldGameTime(World* self, f32 dt)
{
    StepMemoryChecksum();
    Controllable* controlled = GetActiveControllable();
    if (controlled) {
        const ControllableDescriptor* desc = controlled->descriptor();
        if (desc->control) {
            // Only what the player drives gets the real pad.
            PadRecord* pad = (g_padRouting & PAD_ROUTING_PLAYER) ? &g_padRecord : &g_blankPadRecord;
            desc->control(controlled, pad, dt);
        }
    }
    UpdateWorldObjectLists(self);
    UpdateObjectTreeList(&self->activeRoots, dt);
    UpdateAnimationPlayerList(&self->animationPlayers, dt);
    StepObjectFadeList(&self->gameClockFades, dt);
    DispatchDelayedEffectBursts(self);
    UpdateSoundSystem();
    RunQueuedCalls(self);
}

// Saves the position of every part of every updated object as its previous one, before anything moves it. A part
// whose swept contact hit last frame keeps the position it was swept from for one more frame.
void SavePreviousPartPositions(World* self)
{
    SimpleListWalk<Collider> walk;
    for (Collider* object = walk.First(&self->updatedObjects); object; object = walk.Next(object->updatedLink.next)) {
        for (Collider* part = object->firstPart(); part; part = part->nextPart()) {
            if (!part->hasSweptContact) {
                part->descriptor()->savePreviousPosition(part);
            }
            part->hasSweptContact = 0;
        }
    }
}

// Moves a list of root objects.
static inline void MoveRootList(ObjectList* list, f32 dt)
{
    ListWalk walk(list);
    while (PlacedObject* root = NextInList<PlacedObject>(&walk)) {
        root->descriptor()->move(root, dt, 0);
    }
}

// The part of the world's update that runs on the step clock and so goes on while the game is
// paused: the object trees, animation players and fades listed for it, then the moves of its root
// objects, then the queued calls.
void UpdateWorldStepClock(World* self, f32 dt)
{
    if (dt == 0.0f) {
        return;
    }
    UpdateObjectTreeList(&self->stepClockRoots, dt);
    UpdateAnimationPlayerList(&self->stepClockAnimationPlayers, dt);
    StepObjectFadeList(&self->stepClockFades, dt);
    MoveRootList(&self->stepClockRoots, dt);
    RunQueuedCalls(self);
}

// Moves the world's brightness toward its target.
void UpdateWorldBrightness(World* self, f32 dt)
{
    f32 brightness = self->brightness;
    f32 target = self->brightnessTarget;
    if (brightness > target) {
        self->brightness = ApproachValueWithRamp(brightness, target, dt, &g_brightnessFallRamp.ramp, NULL);
    } else if (brightness < target) {
        self->brightness = ApproachValueWithRamp(brightness, target, dt, &g_brightnessRiseRamp, NULL);
    }
}

// Moves the awake bodies.
static inline void MoveWorldBodies(World* self)
{
    ListWalk walk(&self->updatedObjects);
    while (Collider* body = NextInList<Collider>(&walk)) {
        if (body->descriptor()->updateBody) {
            body->descriptor()->updateBody(body, g_gameClock.dt);
        }
    }
}

// Counts how long the awake roots have been at rest. One that has rested long enough falls asleep
// (SolveColliderGroups skips it).
static inline void CountRestFrames(World* self)
{
    ListWalk walk(&self->activeRoots);
    while (PlacedObject* root = NextInList<PlacedObject>(&walk)) {
        if (root->restFrames < REST_FRAMES_SETTLED) {
            if (IsObjectTreeAtRest(root)) {
                root->restFrames++;
            } else {
                ResetRootRestFrames(root);
            }
        }
    }
}

// Tells the objects' scripts what they touch.
static inline void NotifyWorldContacts(World* self)
{
    ListWalk walk(&self->updatedObjects);
    while (Collider* body = NextInList<Collider>(&walk)) {
        body->descriptor()->notifyContactHandlers(body);
        if (body->tracksTouching) {
            UpdateTouchingParts(body);
        }
    }
}

// Releases the animation players that ended this frame.
static inline void ReleaseEndedAnimationPlayers(World* self)
{
    ListWalk walk(&self->endedAnimationPlayers);
    while (AnimationPlayer* player = NextInList<AnimationPlayer>(&walk)) {
        RecycleEndedAnimationPlayer(player);
    }
}

// The world's update, once a frame. It takes its times from the game clock, not from dt. The step clock's part, the
// screen elements, the release of ended animation players, the camera and the brightness run every frame; the rest
// only while game time passes.
void UpdateWorld(World* self, f32 dt)
{
    UpdateWorldStepClock(self, g_gameClock.step);
    if (g_gameClock.dt != 0.0f) {
        UpdateWorldGameTime(self, g_gameClock.dt);

        // Move the bodies: the contacts they start the frame with, then the first half of the solve.
        SavePreviousPartPositions(self);
        UpdateWorldContacts(self, 0);
        SolveColliderGroups(self, SOLVE_HALF_STEP, g_gameClock.dt);
        MoveWorldBodies(self);

        // The contacts that caused, and the solve that takes the bodies apart again.
        UpdateWorldContacts(self, 1);
        SolveColliderGroups(self, SOLVE_VELOCITY | SOLVE_DEPTH, g_gameClock.dt);

        CountRestFrames(self);
        NotifyWorldContacts(self);
        RunDueDelayedScriptCalls(self, g_gameClock.dt);
        RunQueuedCalls(self);
        StepAnimators(g_gameClock.dt);
    }
    UpdateWorldHud(self);
    ReleaseEndedAnimationPlayers(self);
    UpdateCamera(g_camera, 1, g_gameClock.dt);
    UpdateWorldBrightness(self, g_gameClock.step);
}
