// SPDX-License-Identifier: CC0-1.0
// The functions of layer_sum_pose_source.cpp.
#ifndef LAYER_SUM_POSE_SOURCE_H
#define LAYER_SUM_POSE_SOURCE_H

#include "common.h"

struct LayerSumPoseSource;
struct Mat3;
struct Vec4;

void SumLayerPositions(LayerSumPoseSource* self, f32 lead, Vec4* pos, Vec4* vel);
void SumLayerRotations(LayerSumPoseSource* self, f32 lead, Mat3* outRot, Vec4* outSpin);

#endif
