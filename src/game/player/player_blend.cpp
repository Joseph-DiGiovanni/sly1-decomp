// SPDX-License-Identifier: CC0-1.0
// Sly's locomotion blends. A gait blend (GaitClip) mixes walks and runs on level ground, up and
// down slopes, its clips lined up foot by foot; a strafe blend (StrafeClip) mixes the steps sideways,
// ahead and back and the standing still of the wall sneaks and the strafing walk. Both set the character's
// headingVelocity, the ground's motion under his feet: the opposite of the way he moves.
#include "common.h"
#include "player/player.h"
#include "animation/pose_source.h"
#include "player/aim_blend_grid.h"
#include "objects/placed_object.h"
#include "world/level_data_ids.h"
#include "vu0.h"
#include "animation/blend_animation.h"
#include "system/heap.h"
#include "math/vector_math.h"
#include "world/world.h"
#include "physics/collider_span.h"
#include "animation/animation.h"
#include "math/scalar_math.h"
#include "varargs.h"
#include "player/player_blend.h"

// The markers that start the two phases of a foot's cycle (FootPhase).
s32 g_leftFootStepMarkers[] = {GAIT_MARKER_LEFT_FOOT_DOWN, GAIT_MARKER_LEFT_FOOT_UP};
s32 g_rightFootStepMarkers[] = {GAIT_MARKER_RIGHT_FOOT_DOWN, GAIT_MARKER_RIGHT_FOOT_UP};

// The key sequences of a gait blend, one for each foot's steps.
enum GaitSequence { GAIT_SEQUENCE_LEFT_FOOT, GAIT_SEQUENCE_RIGHT_FOOT, GAIT_SEQUENCE_COUNT };

// How many key ranges each sequence has, and where they are in a GaitClip.
s32 g_gaitRangeCounts[] = {FOOT_PHASE_COUNT, FOOT_PHASE_COUNT};
s32 g_gaitRangeOffsets[] = {offsetof(GaitClip, leftFoot), offsetof(GaitClip, rightFoot)};

// Builds the blend of a gait's clips, or none when the level-ground slow clip is missing: reads
// each clip's step times from its markers, its motion and where its feet come down, then has each
// foot's bones timed by that foot's steps.
void CreateGaitBlend(Character* self, GaitClip* clips, BlendAnimation** out)
{
    if (!clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW)].anim) {
        *out = NULL;
        return;
    }
    clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW)].weight = 1.0f;
    FillBlendItemKeyRanges(sizeof(GaitClip), GAIT_CLIP_COUNT, clips, offsetof(GaitClip, leftFoot), FOOT_PHASE_COUNT, g_leftFootStepMarkers);
    FillBlendItemKeyRanges(sizeof(GaitClip), GAIT_CLIP_COUNT, clips, offsetof(GaitClip, rightFoot), FOOT_PHASE_COUNT, g_rightFootStepMarkers);
    for (s32 i = 0; i < GAIT_CLIP_COUNT; i++) {
        GaitClip* clip = &clips[i];
        Animation* anim = clip->anim;
        if (anim) {
            Vec4 startPos;
            Vec4 endPos;
            anim->rootMotionTrack->pos->vt->evaluate(anim->rootMotionTrack->pos, self, 0.0f, 1.0f, 0, &startPos, NULL);
            anim->rootMotionTrack->pos->vt->evaluate(anim->rootMotionTrack->pos, self, anim->length, 1.0f, 0, &endPos, NULL);
            Vu0::V(clip->velocity) = Vu0::DivX(Vu0::Sub(Vu0::Vec::Of(startPos), Vu0::Vec::Of(endPos)),
                                               Vu0::Vec::LoadScalar(anim->length));
            Vec4 leftPos;
            PositionCurve* leftCurve = FindAnimationTrackForObject(clip->anim, self->leftFoot)->pos;
            leftCurve->vt->evaluate(leftCurve, self->leftFoot, clip->leftFoot[FOOT_PHASE_PLANTED].start,
                                    1.0f, 0, &leftPos, NULL);
            Vec4 rightPos;
            PositionCurve* rightCurve = FindAnimationTrackForObject(clip->anim, self->rightFoot)->pos;
            rightCurve->vt->evaluate(rightCurve, self->rightFoot, clip->rightFoot[FOOT_PHASE_PLANTED].start,
                                     1.0f, 0, &rightPos, NULL);
            Vu0::V(clip->footMidpoint) = Vu0::PointBetweenAsVec(leftPos, rightPos, 0.5f);
        }
    }
    BlendAnimation* blend;
    BuildCombinedBlendAnimation(self, sizeof(GaitClip), GAIT_CLIP_COUNT, clips, GAIT_SEQUENCE_COUNT,
                                g_gaitRangeOffsets, g_gaitRangeCounts, &blend);
    // The tracks start out on the left foot's sequence.
    for (s32 i = 0; i < blend->trackCount; i++) {
        AnimationTrack* track = &blend->tracks[i];
        switch (track->targetId) {
        case LEFT_FOOT_TIP_ID ... LEFT_TOES_ID:
            break;
        case RIGHT_FOOT_TIP_ID ... RIGHT_TOES_ID:
            if (track->pos) {
                ((BlendedPositionCurve*)track->pos)->sequence = &blend->sequences[GAIT_SEQUENCE_RIGHT_FOOT];
            }
            if (track->rot) {
                ((BlendedRotationCurve*)track->rot)->sequence = &blend->sequences[GAIT_SEQUENCE_RIGHT_FOOT];
            }
            break;
        default:
            if (track->pos) {
                ((BlendedPositionCurve*)track->pos)->sequence = NULL;
            }
            if (track->rot) {
                ((BlendedRotationCurve*)track->rot)->sequence = NULL;
            }
            break;
        }
    }
    SetBlendItemWeights(blend, sizeof(GaitClip), GAIT_CLIP_COUNT, clips);
    if (out) {
        *out = blend;
    }
}

// Works out the velocity of a gait blend: the sum of the clips' own by their weights. A clip whose foot stays down
// longer than the blend's (planted) counts for more.
void SumGaitVelocities(s32 count, GaitClip* clips, BlendKeyRange* planted, Vec4* out)
{
    Vu0::Q(*out) = Vu0::Zero();
    for (s32 i = 0; i < count; i++) {
        GaitClip* clip = &clips[i];
        f32 share = clip->weight * (clip->leftFoot[FOOT_PHASE_PLANTED].length / planted->length);
        Vu0::Q(*out) = Vu0::MulAddX(Vu0::Q(*out), Vu0::Q(clip->velocity), Vu0::Scalar(share));
    }
}

// Predicts where the next foot comes down, in the world, with the clips of one slope: slow and fast, mixed with
// fastShare of the fast one. swingRemaining is the time until then, as a fraction of the left foot's swing.
void PredictGaitFoothold(Character* self, GaitClip* clips, f32 swingRemaining, f32 fastShare, s32 slow, s32 fast,
                         Vec4* foothold)
{
    GaitClip* slowClip = &clips[slow];
    GaitClip* fastClip = &clips[fast];
    f32 slowShare = 1.0f - fastShare;
    f32 slowPlanted = slowShare * slowClip->leftFoot[FOOT_PHASE_PLANTED].length;
    f32 fastPlanted = fastShare * fastClip->leftFoot[FOOT_PHASE_PLANTED].length;
    f32 planted = slowPlanted + fastPlanted;
    f32 timeLeft = swingRemaining * slowShare * slowClip->leftFoot[FOOT_PHASE_SWINGING].length
        + swingRemaining * fastShare * fastClip->leftFoot[FOOT_PHASE_SWINGING].length;
    Vec4 start, velocity, mid, offset, turned;
    u128 slowVelocityWeight = Vu0::Scalar(slowPlanted / planted);
    u128 slowVelocity = Vu0::Q(slowClip->velocity);
    u128 fastVelocityWeight = Vu0::Scalar(fastPlanted / planted);
    u128 fastVelocity = Vu0::Q(fastClip->velocity);
    Vu0::Q(velocity) = Vu0::MulXSum(slowVelocity, slowVelocityWeight, fastVelocity, fastVelocityWeight);
    u128 probe = Vu0::Q(self->mesh.verts[self->probeIndex]);
    Vu0::Q(start) = Vu0::MulAddX(probe, Vu0::Q(velocity), Vu0::Scalar(timeLeft));
    Vu0::V(mid) = Vu0::PointBetweenAsVec(slowClip->footMidpoint, fastClip->footMidpoint, fastShare);
    Vu0::Q(offset) = Vu0::Sub(Vu0::Q(mid), Vu0::Q(start));
    Vu0::Q(turned) = Vu0::Rotate(self->headingMatrix, Vu0::Q(offset));
    Vu0::Q(*foothold) = Vu0::Add(Vu0::Q(*self->probeVertex), Vu0::Q(turned));
}

// Returns whether the segment meets a collider other than self's own. *ratio takes how far along it the nearest hit is,
// from 0 to 1, or 1 when there is none.
s32 CastSegmentAgainstColliders(PlacedObject* self, Vec4* from, Vec4* to, f32* ratio)
{
    Vec4 start = *from;
    Vec4 end = *to;
    ColliderSpan hit;
    s32 count;
    Collider** colliders;
    PushBackMemoryMark();
    GatherCollidersInBox(self->world, (Collider*)self, &start, &end, NULL, NULL, &count, &colliders);
    Collider* found = FindFirstColliderOnSegment(0, &start, &end, count, colliders, &hit);
    *ratio = found
        ? Vu0::Distance(hit.point[0], start) / Vu0::Distance(start, end)
        : 1.0f;
    PopBackMemoryMark();
    return found != NULL;
}

// The most rows or columns FillBlendWeightGrid takes.
#define BLEND_GRID_SIDE_CAPACITY 16

// Fills a grid of rowCount by columnCount weights, floats that lie stride bytes apart from out on: each is its row's
// weight times its column's. The rows' weights and then the columns' follow as arguments, without the first of either,
// which is what the others leave of 1. Returns whether any weight changed.
s32 FillBlendWeightGrid(s32 stride, s32 rowCount, s32 columnCount, void* out, ...)
{
    f32 rows[BLEND_GRID_SIDE_CAPACITY];
    f32 columns[BLEND_GRID_SIDE_CAPACITY];
    char* arguments = VA_START(out);
    f32 weight = 0.0f; // the rows' sum, then the columns', then each cell's
    s32 i;
    s32 j;
    for (i = 1; i < rowCount; i++) {
        rows[i] = VA_ARG_WORD(arguments, double);
        weight += rows[i];
    }
    rows[0] = 1.0f - weight;
    weight = 0.0f;
    for (j = 1; j < columnCount; j++) {
        columns[j] = VA_ARG_WORD(arguments, double);
        weight += columns[j];
    }
    columns[0] = 1.0f - weight;
    u8* cell = (u8*)out;
    s32 changed = 0;
    for (i = 0; i < rowCount; i++) {
        for (j = 0; j < columnCount; j++) {
            f32* cellWeight = (f32*)cell;
            weight = rows[i] * columns[j];
            if (weight != *cellWeight) {
                *cellWeight = weight;
                changed = 1;
            }
            cell += stride;
        }
    }
    return changed;
}

// The time until a foot (a GaitSequence) comes down, as a fraction of the left foot's swing.
static inline f32 GetSwingRemaining(BlendAnimation* blend, AnimationPlayer* player, s32 foot)
{
    BlendSequence* feet = blend->sequences;
    f32 untilDown = feet[foot].ranges[FOOT_PHASE_PLANTED].start - player->time;
    if (untilDown <= 0.0f) {
        untilDown += blend->length;
    }
    return untilDown / feet[GAIT_SEQUENCE_LEFT_FOOT].ranges[FOOT_PHASE_SWINGING].length;
}

// Passes the clips' weights on to a gait blend, and sets the character's headingVelocity to what they come to.
static inline void ApplyGaitWeights(Character* self, GaitClip* clips, BlendAnimation* blend)
{
    SetBlendItemWeights(blend, sizeof(GaitClip), GAIT_CLIP_COUNT, clips);
    SumGaitVelocities(GAIT_CLIP_COUNT, clips, &blend->sequences[GAIT_SEQUENCE_LEFT_FOOT].ranges[FOOT_PHASE_PLANTED],
                      &self->headingVelocity);
}

// Weighs a gait blend each frame: the slow clips against the fast ones by the speed he moves at, and the three slopes
// by where the next foothold is. A line runs from the foothold uphill through the one on level ground to the one
// downhill, and the place where it meets the ground says how much of each slope to take.
void UpdateGaitBlendWeights(Character* self, GaitClip* clips, BlendAnimation* blend, AnimationPlayer* player)
{
    f32 fastWeight;
    if (!clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_FAST)].anim) {
        fastWeight = 0.0f;
    } else {
        // The weight at which SumGaitVelocities gives his own velocity.
        f32 slowPlanted = clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW)].leftFoot[FOOT_PHASE_PLANTED].length;
        f32 fastPlanted = clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_FAST)].leftFoot[FOOT_PHASE_PLANTED].length;
        f32 aboveSlow = self->headingVelocity.x - clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW)].velocity.x;
        f32 aboveFast = self->headingVelocity.x - clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_FAST)].velocity.x;
        fastWeight = slowPlanted * aboveSlow / (slowPlanted * aboveSlow - fastPlanted * aboveFast);
        fastWeight = ClampBetween(fastWeight, 0.0f, 1.0f);
    }
    f32 downWeight;
    f32 upWeight;
    if (!clips[GAIT_CLIP(GAIT_SLOPE_UP, GAIT_SPEED_SLOW)].anim) {
        downWeight = 0.0f;
        upWeight = 0.0f;
    } else {
        // Only the foot that comes down sooner counts.
        f32 leftRemaining = GetSwingRemaining(blend, player, GAIT_SEQUENCE_LEFT_FOOT);
        f32 rightRemaining = GetSwingRemaining(blend, player, GAIT_SEQUENCE_RIGHT_FOOT);
        f32 swingRemaining = MinF(rightRemaining, leftRemaining);
        Vec4 upFoothold;
        Vec4 levelFoothold;
        f32 hitRatio;
        PredictGaitFoothold(self, clips, swingRemaining, fastWeight, GAIT_CLIP(GAIT_SLOPE_UP, GAIT_SPEED_SLOW),
                            GAIT_CLIP(GAIT_SLOPE_UP, GAIT_SPEED_FAST), &upFoothold);
        PredictGaitFoothold(self, clips, swingRemaining, fastWeight, GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW),
                            GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_FAST), &levelFoothold);
        if (CastSegmentAgainstColliders(self, &upFoothold, &levelFoothold, &hitRatio)) {
            downWeight = 0.0f;
            upWeight = 1.0f - hitRatio;
        } else if (clips[GAIT_CLIP(GAIT_SLOPE_DOWN, GAIT_SPEED_SLOW)].anim) {
            Vec4 downFoothold;
            PredictGaitFoothold(self, clips, swingRemaining, fastWeight, GAIT_CLIP(GAIT_SLOPE_DOWN, GAIT_SPEED_SLOW),
                                GAIT_CLIP(GAIT_SLOPE_DOWN, GAIT_SPEED_FAST), &downFoothold);
            if (CastSegmentAgainstColliders(self, &levelFoothold, &downFoothold, &hitRatio)) {
                downWeight = hitRatio;
                upWeight = 0.0f;
            } else {
                downWeight = 1.0f;
                upWeight = 0.0f;
            }
        } else {
            downWeight = 0.0f;
            upWeight = 0.0f;
        }
    }
    if (FillBlendWeightGrid(sizeof(GaitClip), GAIT_SLOPE_COUNT, GAIT_SPEED_COUNT, clips, upWeight, downWeight, fastWeight)) {
        ApplyGaitWeights(self, clips, blend);
    }
}

// Steers a gait by the stick, with the clips for level ground. The heading follows the stick at once, and the body
// turns after it (ApplyPlayerDefaultSteering). How far the stick is pushed sets the speed, from the slow clip's to the
// fast one's.
void SetGaitBlendFromStick(f32 stickHeading, f32 stickLevel, Character* self, GaitClip* clips, BlendAnimation* blend)
{
    self->heading = stickHeading;
    GaitClip* slow = &clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_SLOW)];
    GaitClip* fast = &clips[GAIT_CLIP(GAIT_SLOPE_LEVEL, GAIT_SPEED_FAST)];
    if (!fast->anim) {
        slow->weight = 1.0f;
        fast->weight = 0.0f;
    } else {
        fast->weight = stickLevel;
        slow->weight = 1.0f - stickLevel;
    }
    clips[GAIT_CLIP(GAIT_SLOPE_UP, GAIT_SPEED_SLOW)].weight = 0.0f;
    clips[GAIT_CLIP(GAIT_SLOPE_DOWN, GAIT_SPEED_SLOW)].weight = 0.0f;
    clips[GAIT_CLIP(GAIT_SLOPE_UP, GAIT_SPEED_FAST)].weight = 0.0f;
    clips[GAIT_CLIP(GAIT_SLOPE_DOWN, GAIT_SPEED_FAST)].weight = 0.0f;
    ApplyGaitWeights(self, clips, blend);
}

// Builds the blend of a strafe's clips, standing still at first.
void CreateStrafeBlend(Character* self, StrafeClip* clips, BlendAnimation** out)
{
    clips[STRAFE_CLIP(STRAFE_STILL, STRAFE_SIDE_RIGHT)].weight = 1.0f;
    for (s32 i = 0; i < STRAFE_CLIP_COUNT; i++) {
        StrafeClip* clip = &clips[i];
        Animation* anim = clip->anim;
        if (anim->rootMotionTrack && anim->rootMotionTrack->pos) {
            Vec4 startPos;
            Vec4 endPos;
            Vec4 delta;
            anim->rootMotionTrack->pos->vt->evaluate(anim->rootMotionTrack->pos, self, 0.0f, 1.0f, 0, &startPos, NULL);
            anim->rootMotionTrack->pos->vt->evaluate(anim->rootMotionTrack->pos, self, anim->length, 1.0f, 0, &endPos, NULL);
            Vu0::Q(delta) = Vu0::Sub(Vu0::Q(endPos), Vu0::Q(startPos));
            Vu0::Q(clip->velocity) = Vu0::MulX(Vu0::Q(delta), Vu0::Scalar(-1.0f / anim->length));
        } else {
            // A clip that steps in place: the motion of the foot that starts out planted.
            switch (i) {
            case STRAFE_CLIP(STRAFE_SIDEWAYS, STRAFE_SIDE_RIGHT):
            case STRAFE_CLIP(STRAFE_AHEAD, STRAFE_SIDE_RIGHT):
            case STRAFE_CLIP(STRAFE_BACK, STRAFE_SIDE_RIGHT):
            case STRAFE_CLIP(STRAFE_STILL, STRAFE_SIDE_RIGHT): {
                PositionCurve* curve = FindAnimationTrackForObject(clip->anim, self->leftFoot)->pos;
                curve->vt->evaluate(curve, self->leftFoot, 0.0f, 1.0f, 0, NULL, &clip->velocity);
                break;
            }
            case STRAFE_CLIP(STRAFE_SIDEWAYS, STRAFE_SIDE_LEFT):
            case STRAFE_CLIP(STRAFE_AHEAD, STRAFE_SIDE_LEFT):
            case STRAFE_CLIP(STRAFE_BACK, STRAFE_SIDE_LEFT):
            case STRAFE_CLIP(STRAFE_STILL, STRAFE_SIDE_LEFT): {
                PositionCurve* curve = FindAnimationTrackForObject(clip->anim, self->rightFoot)->pos;
                curve->vt->evaluate(curve, self->rightFoot, 0.0f, 1.0f, 0, NULL, &clip->velocity);
                break;
            }
            }
        }
    }
    BuildCombinedBlendAnimation(self, sizeof(StrafeClip), STRAFE_CLIP_COUNT, clips, 0, NULL, NULL, out);
    SetBlendItemWeights(*out, sizeof(StrafeClip), STRAFE_CLIP_COUNT, clips);
}

// How much of a clip's motion, played at the given rate, headingVelocity asks for: 1 for all of it, 0 when it points
// the other way.
static inline f32 GetStrafeShare(Player* self, const StrafeClip* clip, f32 rate)
{
    f32 full = rate * Vu0::ToFpuFloat(Vu0::Dot(Vu0::Q(clip->velocity), Vu0::Q(clip->velocity)));
    return MaxF(Vu0::ToFpuFloat(Vu0::Dot(Vu0::Q(self->headingVelocity), Vu0::Q(clip->velocity))) / full, 0.0f);
}

// Weighs the clips of one side by headingVelocity: each direction by its share (GetStrafeShare), scaled down when they
// come to more than 1 together. Standing still takes what is left of 1.
static inline void WeighStrafeClips(Player* self, StrafeClip* clips, s32 side, f32 rate)
{
    StrafeClip* sideways = &clips[STRAFE_CLIP(STRAFE_SIDEWAYS, side)];
    StrafeClip* ahead = &clips[STRAFE_CLIP(STRAFE_AHEAD, side)];
    StrafeClip* back = &clips[STRAFE_CLIP(STRAFE_BACK, side)];
    StrafeClip* still = &clips[STRAFE_CLIP(STRAFE_STILL, side)];
    sideways->weight = GetStrafeShare(self, sideways, rate);
    ahead->weight = GetStrafeShare(self, ahead, rate);
    back->weight = GetStrafeShare(self, back, rate);
    f32 sum = sideways->weight + ahead->weight + back->weight;
    if (sum < 1.0f) {
        still->weight = 1.0f - sum;
    } else {
        sideways->weight /= sum;
        ahead->weight /= sum;
        back->weight /= sum;
        still->weight = 0.0f;
    }
}

// Weighs a strafe blend each frame by headingVelocity, with the clips of the side he strafes to:
// chosen once and kept until the move ends or its clip loops (Player::strafeSide). headingVelocity
// then becomes what the weighed clips give.
void UpdateStrafeBlendWeights(Player* self, StrafeClip* clips, BlendAnimation* blend)
{
    Vec4 sum;
    f32 rate = self->stateAnimPlayer->speed;
    if (self->strafeSide == STRAFE_SIDE_NONE) {
        StrafeClip* rightClip = &clips[STRAFE_CLIP(STRAFE_SIDEWAYS, STRAFE_SIDE_RIGHT)];
        if (Vu0::ToFloat(Vu0::Dot(Vu0::Q(self->headingVelocity), Vu0::Q(rightClip->velocity))) < 0.0f) {
            self->strafeSide = STRAFE_SIDE_LEFT;
        } else {
            self->strafeSide = STRAFE_SIDE_RIGHT;
        }
    }
    for (s32 i = 0; i < STRAFE_CLIP_COUNT; i++) {
        clips[i].weight = 0.0f;
    }
    switch (self->strafeSide) {
    case STRAFE_SIDE_NONE:
        break;
    case STRAFE_SIDE_RIGHT:
        WeighStrafeClips(self, clips, STRAFE_SIDE_RIGHT, rate);
        break;
    case STRAFE_SIDE_LEFT:
        WeighStrafeClips(self, clips, STRAFE_SIDE_LEFT, rate);
        break;
    }
    Vu0::Q(sum) = Vu0::Zero();
    for (s32 i = 0; i < STRAFE_CLIP_COUNT; i++) {
        StrafeClip* clip = &clips[i];
        Vu0::Q(sum) = Vu0::MulAddX(Vu0::Q(sum), Vu0::Q(clip->velocity), Vu0::LoadScalar(clip->weight));
    }
    Vu0::Q(self->headingVelocity) = Vu0::MulX(Vu0::Q(sum), Vu0::Scalar(rate));
    SetBlendItemWeights(blend, sizeof(StrafeClip), STRAFE_CLIP_COUNT, clips);
}

// Sets headingVelocity to the motion of one side's clips, by how much of each direction is wanted.
static inline void MixStrafeVelocity(Player* self, const StrafeClip* clips, s32 side, f32 sideways, f32 forward)
{
    u128 sidewaysShare = Vu0::Scalar(sideways);
    u128 aheadShare = Vu0::Scalar(Greater(forward, 0.0f));
    u128 backShare = Vu0::Scalar(-Lesser(forward, 0.0f));
    Vu0::Q(self->headingVelocity) =
        Vu0::MulXSum3(Vu0::Q(clips[STRAFE_CLIP(STRAFE_SIDEWAYS, side)].velocity), sidewaysShare,
                      Vu0::Q(clips[STRAFE_CLIP(STRAFE_AHEAD, side)].velocity), aheadShare,
                      Vu0::Q(clips[STRAFE_CLIP(STRAFE_BACK, side)].velocity), backShare);
}

// How fast he must move sideways for the stick to choose the side he strafes to.
#define STRAFE_SIDE_MIN_SPEED 10.0f

// Sets headingVelocity by the stick while he strafes, which does not turn him: the motion of the clips of the side the
// stick points to, each direction by the stick's part along it. While he strafes to one side, a push to the other is
// meant not to count.
// Bug: STRAFE_SIDE_MIN_SPEED is a speed, but the caller passes the stick's level (0 to 1), which never reaches it, so
// the stick never chooses the side here. UpdateStrafeBlendWeights makes up for it: it chooses the side, and gives no
// weight to a push to the other one.
void SetStrafeVelocityFromStick(Player* self, const StrafeClip* clips, BlendAnimation* blend, f32 stickHeading,
                                f32 stickLevel)
{
    Vec4 stick; // x ahead, y to his left
    ComputePolarOffset(&stick, stickHeading - self->heading, stickLevel, 0.0f);
    f32 side; // a StrafeSide, kept as a float
    if (stick.y > STRAFE_SIDE_MIN_SPEED) {
        if (self->strafeSide == STRAFE_SIDE_RIGHT) {
            stick.y = 0.0f;
            side = STRAFE_SIDE_RIGHT;
        } else {
            side = STRAFE_SIDE_LEFT;
        }
    } else if (stick.y < -STRAFE_SIDE_MIN_SPEED) {
        if (self->strafeSide == STRAFE_SIDE_LEFT) {
            stick.y = 0.0f;
            side = STRAFE_SIDE_LEFT;
        } else {
            side = STRAFE_SIDE_RIGHT;
        }
    } else if (self->strafeSide == STRAFE_SIDE_NONE) {
        side = STRAFE_SIDE_RIGHT;
    } else {
        side = self->strafeSide;
    }
    if (side == STRAFE_SIDE_LEFT) {
        MixStrafeVelocity(self, clips, STRAFE_SIDE_LEFT, stick.y, stick.x);
    } else {
        MixStrafeVelocity(self, clips, STRAFE_SIDE_RIGHT, -stick.y, stick.x);
    }
    self->headingVelocity.z = 0.0f;
    Vu0::Q(self->headingVelocity) = Vu0::MulX(Vu0::Q(self->headingVelocity), Vu0::LoadScalar(self->stateAnimPlayer->speed));
}
