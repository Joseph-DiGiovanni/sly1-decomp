// SPDX-License-Identifier: CC0-1.0
// Sly's strafes: a strafe blend (StrafeClip) mixes the steps sideways, ahead and back and the standing still of
// the wall sneaks and the strafing walk. It sets the character's headingVelocity, the ground's motion under his
// feet: the opposite of the way he moves.
#include "common.h"
#include "player/player.h"
#include "objects/placed_object.h"
#include "vu0.h"
#include "animation/blend_animation.h"
#include "math/vector_math.h"
#include "animation/animation.h"
#include "math/scalar_math.h"
#include "player/player_strafe.h"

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
