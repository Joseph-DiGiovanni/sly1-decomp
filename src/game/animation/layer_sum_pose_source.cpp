// SPDX-License-Identifier: CC0-1.0
// The pose source that adds up the poses of the sources after it (LayerSumPoseSource, pose_source.h).
#include "common.h"
#include "objects/placed_object.h"
#include "animation/pose_source.h"
#include "system/list_walk.h"
#include "vu0.h"
#include "math/mul_rotation.h"
#include "math/matrix.h"
#include "animation/layer_sum_pose_source.h"
#include "world/class_descriptors.h"
#include "world/global_tables.h"

// Whether a pose source in this mode has a pose to add.
#define POSE_MODE_GIVES_POSE(mode) ((mode) != POSE_SOURCE_MODE_UNSET && (mode) != POSE_SOURCE_MODE_END_OF_CHAIN)

// The position of the owner lead seconds from now: its initial one plus the offsets of the next count pose sources that
// have a position, and the sum of their velocities.
void SumLayerPositions(LayerSumPoseSource* self, f32 lead, Vec4* pos, Vec4* vel)
{
    SimpleListWalk<PoseSource> walk;
    Vec4 sourcePos;
    Vec4 sourceVel;
    Vec4 offset;
    PlacedObject* owner = self->owner;
    *pos = owner->initialPos;
    *vel = g_zeroVector;
    PoseSource* source = self;
    s32 left = self->count;
    while (left > 0) {
        source = walk.Next(source->link.next);
        if (!source) {
            break;
        }
        // The owner's own pose counts, but adds nothing.
        if (POSE_MODE_GIVES_POSE(source->positionMode)) {
            if (source->vt != &g_restPoseSourceMethods) {
                source->vt->getPosition(source, lead, &sourcePos, &sourceVel);
                Vu0::Q(offset) = Vu0::Sub(Vu0::Q(sourcePos), Vu0::Q(owner->initialPos));
                Vu0::Q(*pos) = Vu0::Add(Vu0::Q(*pos), Vu0::Q(offset));
                Vu0::Q(*vel) = Vu0::Add(Vu0::Q(*vel), Vu0::Q(sourceVel));
            }
            left--;
        }
    }
}

// The same for the rotation: the owner's initial one, turned in order by each source's turn away from it. Each turn
// also turns the spin summed so far, and then the source's own spin is added.
void SumLayerRotations(LayerSumPoseSource* self, f32 lead, Mat3* outRot, Vec4* outSpin)
{
    SimpleListWalk<PoseSource> walk;
    Mat3 ownerRot;
    Mat3 sourceRot;
    Mat3 turn;
    Vec4 sourceSpin;
    PlacedObject* owner = self->owner;
    *outRot = owner->initialRot;
    *outSpin = g_zeroVector;
    owner->descriptor()->applyFrameOffsetToPose(owner, outRot, NULL);
    ownerRot = *outRot;
    PoseSource* source = self;
    s32 left = self->count;
    while (left > 0) {
        source = walk.Next(source->link.next);
        if (!source) {
            break;
        }
        if (POSE_MODE_GIVES_POSE(source->rotationMode)) {
            if (source->vt != &g_restPoseSourceMethods) {
                source->vt->getRotation(source, lead, &sourceRot, &sourceSpin);
                ComputeTurnBetweenRotations(&ownerRot, &sourceRot, &turn);
                *outRot = MulRotation(turn, *outRot);
                Vu0::Q(*outSpin) = Vu0::Rotate(turn, Vu0::Q(*outSpin));
                Vu0::Q(*outSpin) = Vu0::Add(Vu0::Q(*outSpin), Vu0::Q(sourceSpin));
            }
            left--;
        }
    }
}
