// SPDX-License-Identifier: CC0-1.0
// The functions of additive_pose.cpp.
#ifndef ADDITIVE_POSE_H
#define ADDITIVE_POSE_H

#include "common.h"

struct LayerSumPoseSource;
struct Mat3;
struct Vec4;

void SumLayerPositions(LayerSumPoseSource* self, f32 lead, Vec4* pos, Vec4* vel);
void SumLayerRotations(LayerSumPoseSource* self, f32 lead, Mat3* outRot, Vec4* outSpin);

#endif
