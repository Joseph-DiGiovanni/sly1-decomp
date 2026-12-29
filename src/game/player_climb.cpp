// SPDX-License-Identifier: CC0-1.0
// The player on a climbable (PLAYER_STATE_CLIMB), the pipes, ropes and poles he takes hold of with the cane.
#include "common.h"
#include "pose_source.h"
#include "animation.h"
#include "pad_record.h"
#include "player_state.h"
#include "player.h"
#include "player_control.h"
#include "game_clock.h"
#include "vu0.h"
#include "placed_object.h"
#include "collider.h"
#include "path_curve_object.h"
#include "ramp_profile.h"
#include "functions/base_object.h"
#include "functions/blend_animation.h"
#include "functions/camera.h"
#include "functions/matrix.h"
#include "functions/placed_object.h"
#include "functions/animation.h"
#include "functions/player.h"
#include "functions/player_climb.h"
#include "functions/math_helpers.h"
#include "functions/vector_math.h"
#include "functions/world_builtins.h"
#include "functions/collider_contact.h"
#include "class_id.h"
#include "scalar_math.h"
#include "normalize.h"
#include "functions/curve_segment.h"
#include "functions/game_clock.h"
#include "functions/global_tables.h"
#include "libm.h"

#define CLIMB_OPPOSITE_DOT -0.9f    // two unit directions with a smaller dot product count as opposite
#define CLIMB_IDLE_LEVEL 0.01f      // the stick counts as let go up to this level
#define CLIMB_IDLE_SPEED 0.01f      // he counts as standing still below this speed
#define CLIMB_STOP_TIME 0.2f        // the seconds he takes to stop at the end of a climbable

f32 g_climbFinishMargin = 35.0f;
f32 g_climbStartMargin = 100.0f;
f32 g_climbSteepSlope = 0.5f;
f32 g_climbTurnSlopeLimit = 0.3f;
f32 g_climbUnusedFloat = 10.0f;     // unused
f32 g_climbProbeDistance = 50.0f;
f32 g_climbSpeedEaseRate = 1.0f;
f32 g_climbTurnThreshold = 0.4f;
f32 g_climbFrameProbeStep = 10.0f;
RampProfile g_climbPoseOffsetRamp = { 1500.0f, 0.0f, 0.5f, 0.0f };

// Builds the blend of the two climbing clips and measures their speeds, and finds the hand and foot points
// that the idle clip holds a climbable by.
void CreatePlayerClimbBlend(Player* self)
{
    Vec4 velocity;
    for (s32 i = 0; i < PLAYER_CLIMB_CLIP_COUNT; i++) {
        ClimbClip* clip = &self->climbClips[i];
        SampleAnimationFrameChain(clip->anim, 0.0f, 1.0f, self->rightFoot, self, 1, NULL, NULL, &velocity, NULL);
        clip->speed = velocity.z;
    }
    BuildCombinedBlendAnimation(self, sizeof(ClimbClip), PLAYER_CLIMB_CLIP_COUNT, self->climbClips, 0, NULL,
                                NULL, &self->climbBlend);
    SampleAnimationFrameChain(self->climbIdleAnim, 0.0f, 1.0f, self->leftHand, self, 1, &self->climbHandPoint, NULL, NULL, NULL);
    SampleAnimationFrameChain(self->climbIdleAnim, 0.0f, 1.0f, self->rightFoot, self, 1, &self->climbFootPoint, NULL, NULL, NULL);
    self->climbHandPoint.x = self->climbFootPoint.x = (self->climbHandPoint.x + self->climbFootPoint.x) * 0.5f;
    self->climbHandPoint.y = self->climbFootPoint.y = 0.0f;
}

// How far a probe is from the length asked for: the first is right there, the next ones ever farther to either side.
static inline f32 GetProbeOffset(s32 probe)
{
    if (probe & 1) {
        return (f32)(probe + 1) * g_climbFrameProbeStep;
    }
    return (f32)probe * -g_climbFrameProbeStep;
}

// Finds the player's frame on a climbable at a length along it: z along the curve and x along its front axis, with y
// and z reversed when he climbs against the curve. The front axis is given at the curve's start and carried along by
// the shortest turn between the two directions. Where the curve runs nearly opposite to its start that turn is
// undefined, so it is taken at the nearest place where the curve does not.
void ComputeClimbFrameAt(Player* self, Climbable* climbable, Mat3* out, f32 length)
{
    PathCurve* curve = climbable->curve;
    Vec4 startDir;
    Vec4 firstDir;
    Vec4 dir;
    f32 endLength = curve->vt->endLength(curve);
    SAMPLE_CURVE_AT_TIME(curve, curve->times[0], NULL, &startDir);
    Vu0::Q(startDir) = Vu0::NormalizeOr(Vu0::Q(startDir), Vu0::Q(g_unitXVector));
    for (s32 probe = 0;; probe++) {
        f32 probeAt = length + GetProbeOffset(probe);
        if (!curve->wrap) {
            // Bug: endLength is held against the given length, not the probed one, so a length past the curve's end
            // never leaves the loop.
            if (probeAt < curve->lengths[0] || length > endLength) {
                continue;
            }
        } else {
            probeAt = WrapModulo(probeAt, endLength);
        }
        Vec4 ahead;
        Vec4 behind;
        SAMPLE_CURVE_AT_LENGTH(curve, probeAt + g_climbProbeDistance, &ahead, NULL);
        SAMPLE_CURVE_AT_LENGTH(curve, probeAt - g_climbProbeDistance, &behind, NULL);
        Vu0::Set(dir, Vu0::NormalizeOr(Vu0::Sub(Vu0::Q(ahead), Vu0::Q(behind)), Vu0::Q(g_unitZVector)));
        if (probe == 0) {
            firstDir = dir;
        }
        if (Vu0::ToFloat(Vu0::Dot(Vu0::Q(startDir), Vu0::Q(dir))) > CLIMB_OPPOSITE_DOT) {
            break;
        }
    }
    Mat3 arc;
    BuildShortestArcRotation(&startDir, &dir, &arc);
    // The front axis, turned with the curve from its start.
    Vec4 front;
    Vu0::Q(front) = Vu0::Rotate(arc, Vu0::Q(climbable->frontAxis));
    TransformDirectionBetweenFrames(climbable->parent, NULL, &firstDir, &firstDir);
    TransformDirectionBetweenFrames(climbable->parent, NULL, &front, &front);
    Mat3 frame;
    Vu0::Set(frame.r[2], Vu0::NormalizeOr(Vu0::Q(firstDir), Vu0::Q(g_unitZVector)));
    Vu0::Set(frame.r[1], Vu0::NormalizeOr(Vu0::Cross(Vu0::Q(frame.r[2]), Vu0::Q(front)), Vu0::Q(g_unitYVector)));
    Vu0::Set(frame.r[0], Vu0::Cross(Vu0::Q(frame.r[1]), Vu0::Q(frame.r[2])));
    if (self->climbReversed) {
        Vu0::V(frame.r[1]) = Vu0::MulX(Vu0::Vec::Of(frame.r[1]), Vu0::Vec::Scalar(-1.0f));
        Vu0::V(frame.r[2]) = Vu0::MulX(Vu0::Vec::Of(frame.r[2]), Vu0::Vec::Scalar(-1.0f));
    }
    if (out) {
        *out = frame;
    }
}

// Turns the player to his frame on the climbable, over the rest of the clip while he takes hold or turns
// round.
void StepPlayerClimbing(Player* self)
{
    Mat3 placed;
    Mat3 goal;
    ComputeClimbFrameAt(self, self->climbable, &placed, self->climbPos);
    if (self->subState == PLAYER_SUBSTATE_CLIMB_GRAB || self->subState == PLAYER_SUBSTATE_CLIMB_TURN) {
        f32 clipLeft = self->stateAnimPlayer->anim->length - self->stateAnimPlayer->time;
        BlendRotationsWithSpin(MaxF(g_gameClock.dt, clipLeft), g_gameClock.dt, 1.0f, &self->rot, &self->spin, &placed,
                               &g_zeroVector, &goal, NULL, NULL);
    } else {
        goal = placed;
    }
    Mat3 delta;
    Vec4 axis;
    f32 angle;
    ComputeTurnBetweenRotations(&self->rot, &goal, &delta);
    ConvertMatrixToAxisAngle(&delta, &angle, &axis);
    Vu0::Q(self->spin) = Vu0::MulX(Vu0::Q(axis), Vu0::Scalar(angle / g_gameClock.dt));
}

// Where he comes to a stop near either end of an open curve: farther from the end at his feet.
static inline void GetClimbLimits(Player* self, PathCurve* curve, f32* start, f32* end)
{
    if (self->climbReversed) {
        *start = curve->lengths[0] + g_climbFinishMargin;
        *end = curve->lengths[curve->count - 1] - g_climbStartMargin;
    } else {
        *start = curve->lengths[0] + g_climbStartMargin;
        *end = curve->lengths[curve->count - 1] - g_climbFinishMargin;
    }
}

// Moves the player along his climbable each frame, as the stick or a script asks (ClimbDrive). Under the stick he also
// turns round, if he is head down on a steep stretch or keeps moving backward on a flatter one.
void ControlPlayerClimbing(Player* self, PadRecord* pad)
{
    Climbable* climbable = self->climbable;
    PathCurve* curve = climbable->curve;
    Vu0::Q(self->climbPoseOffset) = ApproachPointWithRamp(Vu0::Q(self->climbPoseOffset), Vu0::Q(g_zeroVector),
                                                          g_gameClock.dt, &g_climbPoseOffsetRamp.ramp, NULL);
    if (self->subState == PLAYER_SUBSTATE_CLIMB_GRAB || self->subState == PLAYER_SUBSTATE_CLIMB_TURN) {
        Vu0::Set(self->headingVelocity, Vu0::Zero());
        return;
    }
    Vec4 aheadPoint;
    Vec4 behindPoint;
    Vec4 aheadOnScreen;
    Vec4 behindOnScreen;
    Vec4 dir;
    SAMPLE_CURVE_AT_LENGTH(curve, self->climbPos + g_climbProbeDistance, &aheadPoint, NULL);
    SAMPLE_CURVE_AT_LENGTH(curve, self->climbPos - g_climbProbeDistance, &behindPoint, NULL);
    TransformPointBetweenFrames(climbable->parent, NULL, &aheadPoint, &aheadPoint);
    TransformPointBetweenFrames(climbable->parent, NULL, &behindPoint, &behindPoint);
    Vu0::Set(dir, Vu0::NormalizeOr(Vu0::Sub(Vu0::Q(aheadPoint), Vu0::Q(behindPoint)), Vu0::Q(g_unitZVector)));
    // Under the stick he turns round to be head up on a steep stretch or, on a flatter one, once he has moved backward
    // for a while.
    if (self->climbDrive == CLIMB_DRIVE_STICK) {
        if (fabsf(dir.z) > g_climbSteepSlope) {
            if (dir.z > 0.0f) {
                if (self->climbReversed) {
                    SetPlayerState(self, PLAYER_STATE_CLIMB, PLAYER_SUBSTATE_CLIMB_TURN);
                    return;
                }
            } else if (!self->climbReversed) {
                SetPlayerState(self, PLAYER_STATE_CLIMB, PLAYER_SUBSTATE_CLIMB_TURN);
                return;
            }
        }
        if ((self->climbSpeedEased > g_climbTurnThreshold && self->climbReversed && dir.z > -g_climbTurnSlopeLimit)
            || (self->climbSpeedEased < -g_climbTurnThreshold && !self->climbReversed
                && dir.z < g_climbTurnSlopeLimit)) {
            SetPlayerState(self, PLAYER_STATE_CLIMB, PLAYER_SUBSTATE_CLIMB_TURN);
            return;
        }
    }
    // The climbable's direction on screen, or its steering guide's, to read the stick against.
    if (!climbable->steerGuide) {
        ProjectPointToCamera(g_camera, &aheadPoint, &aheadOnScreen);
        ProjectPointToCamera(g_camera, &behindPoint, &behindOnScreen);
    } else {
        Vec4 guidePoint;
        Vec4 worldPoint;
        f32 guideLength;
        PlacedObject* frame = climbable->steerGuide->parent;
        PathCurve* guide = climbable->steerGuide->curve;
        TransformPointBetweenFrames(NULL, frame, &self->worldPos, &guidePoint);
        FIND_NEAREST_CURVE_POINT(guide, &guidePoint, NULL, NULL, NULL, NULL, &guideLength);
        guideLength = ClampBetween(guideLength, g_climbProbeDistance, guide->vt->endLength(guide) - g_climbProbeDistance);
        SAMPLE_CURVE_AT_LENGTH(guide, guideLength + g_climbProbeDistance, &guidePoint, NULL);
        // Bug: both points are projected as they are in the guide's frame; worldPoint is not used. When a guide's
        // parent is not at the world's origin, or is turned, the stick is read against the wrong direction.
        TransformPointBetweenFrames(frame, NULL, &guidePoint, &worldPoint);
        ProjectPointToCamera(g_camera, &guidePoint, &aheadOnScreen);
        SAMPLE_CURVE_AT_LENGTH(guide, guideLength - g_climbProbeDistance, &guidePoint, NULL);
        TransformPointBetweenFrames(frame, NULL, &guidePoint, &worldPoint);
        ProjectPointToCamera(g_camera, &guidePoint, &behindOnScreen);
    }
    Vu0::Set(dir, Vu0::Sub(Vu0::Q(aheadOnScreen), Vu0::Q(behindOnScreen)));
    FlattenDirection(dir, g_unitYVector);
    // Which way to climb and how hard, from 0 for the slow clip's speed to 1 for the fast one's.
    s32 subState;
    f32 amount;
    switch (self->climbDrive) {
    case CLIMB_DRIVE_FORWARD:
        subState = self->climbReversed ? PLAYER_SUBSTATE_CLIMB_BACKWARD : PLAYER_SUBSTATE_CLIMB_FORWARD;
        amount = 1.0f;
        break;
    case CLIMB_DRIVE_BACKWARD:
        subState = self->climbReversed ? PLAYER_SUBSTATE_CLIMB_FORWARD : PLAYER_SUBSTATE_CLIMB_BACKWARD;
        amount = 1.0f;
        break;
    default: {
        Vec4 stick;
        Vu0::Set(stick, Vu0::FromFloats(pad->leftStick.x, pad->leftStick.y, 0.0f));
        f32 stickLength = NormalizeVector(stick, g_zeroVector);
        amount = Vu0::ToFloat(Vu0::Dot(Vu0::Q(dir), Vu0::Q(stick)));
        UpdatePathStickSide(self, amount, stickLength, stickLength);
        switch (self->pathStickSide) {
        case PATH_STICK_FORWARD:
            subState = self->climbReversed ? PLAYER_SUBSTATE_CLIMB_BACKWARD : PLAYER_SUBSTATE_CLIMB_FORWARD;
            amount = stickLength;
            break;
        case PATH_STICK_BACKWARD:
            subState = self->climbReversed ? PLAYER_SUBSTATE_CLIMB_FORWARD : PLAYER_SUBSTATE_CLIMB_BACKWARD;
            amount = stickLength;
            break;
        case PATH_STICK_NONE:
            subState = PLAYER_SUBSTATE_CLIMB_IDLE;
            amount = 0.0f;
            break;
        }
        break;
    }
    }
    // How fast his feet go, between the two clips' speeds; he moves the other way along the curve.
    f32 footVelocity;
    if (amount > CLIMB_IDLE_LEVEL) {
        footVelocity = Lerp(amount, self->climbClips[GAIT_SPEED_SLOW].speed, self->climbClips[GAIT_SPEED_FAST].speed);
        if (subState == PLAYER_SUBSTATE_CLIMB_BACKWARD) {
            footVelocity = -footVelocity;
        }
    } else {
        footVelocity = 0.0f;
        subState = PLAYER_SUBSTATE_CLIMB_IDLE;
    }
    if (self->climbReversed) {
        footVelocity = -footVelocity;
    }
    RampProfileHead ramp;
    f32 easeStep = g_climbSpeedEaseRate * g_gameClock.dt;
    ramp.maxSpeed = fabsf(self->climbClips[GAIT_SPEED_FAST].speed);
    ramp.endSpeed = 0.0f;
    ramp.rampTime = CLIMB_STOP_TIME;
    self->climbSpeedEased = -easeStep * footVelocity / ramp.maxSpeed + (1.0f - easeStep) * self->climbSpeedEased;
    // Slow to a stop before either end of an open curve.
    if (!curve->wrap) {
        f32 startStop;
        f32 endStop;
        f32 startStopSpeed;
        f32 endStopSpeed;
        GetClimbLimits(self, curve, &startStop, &endStop);
        ApproachValueWithRamp(self->climbPos, startStop, g_gameClock.dt, &ramp, &startStopSpeed);
        ApproachValueWithRamp(self->climbPos, endStop, g_gameClock.dt, &ramp, &endStopSpeed);
        footVelocity = ClampBetween(footVelocity, -endStopSpeed, -startStopSpeed);
    }
    self->climbSpeed = -footVelocity;
    self->climbPos += self->climbSpeed * g_gameClock.dt;
    if (curve->wrap) {
        self->climbPos = WrapModulo(self->climbPos, curve->vt->endLength(curve));
    }
    if (fabsf(footVelocity) < CLIMB_IDLE_SPEED) {
        subState = PLAYER_SUBSTATE_CLIMB_IDLE;
        SetPlayerClimbDrive(self, CLIMB_DRIVE_STICK);
    } else {
        // Weigh the clips by the speed the ends allow: amount is now the fast one's weight.
        amount = (fabsf(footVelocity) - fabsf(self->climbClips[GAIT_SPEED_SLOW].speed)) /
                 (fabsf(self->climbClips[GAIT_SPEED_FAST].speed) - fabsf(self->climbClips[GAIT_SPEED_SLOW].speed));
        amount = ClampBetween(amount, 0.0f, 1.0f);
        self->climbClips[GAIT_SPEED_FAST].weight = amount;
        self->climbClips[GAIT_SPEED_SLOW].weight = 1.0f - amount;
        SetBlendItemWeights(self->climbBlend, sizeof(ClimbClip), PLAYER_CLIMB_CLIP_COUNT, self->climbClips);
    }
    SetPlayerState(self, PLAYER_STATE_CLIMB, subState);
}

// Adds a contact that takes back the part of offset along axis.
static inline void PinAlongAxis(Player* self, Climbable* climbable, Vec4* point, Vec4* axis, Vec4* offset, BodyContact** list)
{
    CreatePooledContact(self, (Collider*)climbable->parent, point, axis,
                        Vu0::ToFpuFloat(Vu0::Dot(Vu0::Q(*offset), Vu0::Q(*axis))), CONTACT_KIND_TWO_SIDED, NULL,
                        NULL, list);
}

// Holds the player's hands to the climbable with three contacts, one along the curve and two across it.
void PinPlayerToClimbable(Player* self)
{
    Climbable* climbable = self->climbable;
    BodyContact** mirror;
    BodyContact** head;
    // The contacts join the row of the climbable's root, or the player's extra contacts.
    if (climbable->parent && (climbable->parent->desc->flags & CLASS_FLAG_COLLIDER) != 0) {
        ContactRow* row = FindPlayerContactRow(self, ((Collider*)climbable->parent)->body());
        head = &row->head;
        mirror = row->mirrorHead;
    } else {
        head = mirror = &self->extraContacts;
    }
    Vec4 pos;
    Vec4 dir;
    Vec4 handPoint;
    Vec4 delta;
    Vec4 perp[2];
    SAMPLE_CURVE_AT_LENGTH(self->climbable->curve, self->climbPos, &pos, &dir);
    TransformPointBetweenFrames(self->climbable->parent, NULL, &pos, &pos);
    TransformDirectionBetweenFrames(self->climbable->parent, NULL, &dir, &dir);
    Vu0::Set(dir, Vu0::NormalizeOr(Vu0::Q(dir), Vu0::Q(g_unitZVector)));
    BuildPerpendicularPair(&dir, perp, &g_unitXVector, &g_unitZVector);
    TransformPointBetweenFrames(self, NULL, &self->climbHandPoint, &handPoint);
    Vu0::Q(delta) = Vu0::Sub(Vu0::Add(Vu0::Q(handPoint), Vu0::Q(self->climbPoseOffset)), Vu0::Q(pos));
    PinAlongAxis(self, climbable, &handPoint, &perp[0], &delta, head);
    PinAlongAxis(self, climbable, &handPoint, &perp[1], &delta, head);
    PinAlongAxis(self, climbable, &handPoint, &dir, &delta, head);
    *mirror = *head;
}

// Has a script drive the climb one way along the climbable, or gives it back to the stick (ClimbDrive). While a script
// drives him, the pad is taken from the player and the picture is letterboxed.
void SetPlayerClimbDrive(Player* self, s32 mode)
{
    if (self->climbDrive == mode) {
        return;
    }
    if (self->climbDrive == CLIMB_DRIVE_STICK) {
        AcquirePadSelectFlag(self->world);
        ShowLetterbox(self->world);
    }
    self->climbDrive = mode;
    if (mode == CLIMB_DRIVE_STICK) {
        ReleasePadSelectFlag(self->world);
        HideLetterbox(self->world);
    }
}

// Puts the player on a climbable, at the place nearest him, and has him take hold. When he goes there from another
// climbable, the scripts of both are told, and he is told of the new one's notifications instead of the old one's.
void GrabClimbable(Player* self, Climbable* climbable)
{
    Vec4 pos;
    if (self->climbable != climbable) {
        if (self->state == PLAYER_STATE_CLIMB) {
            TriggerScriptEvent(self->climbable, SCRIPT_EVENT_DEACTIVATED, 0, NULL);
            self->climbable->desc->removeListener(self->climbable, self);
            TriggerScriptEvent(climbable, SCRIPT_EVENT_ACTIVATED, 0, NULL);
            climbable->desc->addListener(climbable, self);
        }
        self->climbable = climbable;
        self->swingHook = NULL;
        self->aimTarget = NULL;
        TransformPointBetweenFrames(NULL, climbable->parent, &self->worldPos, &pos);
        FIND_NEAREST_CURVE_POINT(climbable->curve, &pos, NULL, NULL, NULL, NULL, &self->climbGrabPos);
    }
    Mat3 rot;
    ComputeClimbFrameAt(self, climbable, &rot, self->climbGrabPos);
    self->descriptor()->setRotation(self, &rot);
    SAMPLE_CURVE_AT_LENGTH(climbable->curve, self->climbGrabPos, &pos, NULL);
    Vec4 localPoint;
    Vec4 worldPos;
    TransformPointBetweenFrames(climbable->parent, self, &pos, &localPoint);
    Vu0::Q(localPoint) = Vu0::Sub(Vu0::Q(localPoint), Vu0::Q(self->climbHandPoint));
    TransformPointBetweenFrames(self, NULL, &localPoint, &worldPos);
    self->descriptor()->setPosition(self, &worldPos);
    SetPlayerState(self, PLAYER_STATE_CLIMB, PLAYER_SUBSTATE_CLIMB_GRAB);
}
