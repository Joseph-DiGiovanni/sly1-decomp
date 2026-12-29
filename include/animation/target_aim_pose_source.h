// SPDX-License-Identifier: CC0-1.0
// The functions and globals of target_aim_pose_source.cpp.
#ifndef TARGET_AIM_POSE_SOURCE_H
#define TARGET_AIM_POSE_SOURCE_H

#include "common.h"
#include "math/quadratic_curve.h"
#include "math/value_range.h"

struct BaseObject;
struct Mat3;
struct PlacedObject;
struct TargetAimPoseSource;
struct Vec4;

void InitTargetAimPoseSource(TargetAimPoseSource* self, PlacedObject* owner);
void AssignAimTarget(TargetAimPoseSource* self, BaseObject* object, const Vec4* point);
PlacedObject* ResolveAimTarget(TargetAimPoseSource* self);
void SwitchAimByTargetDistance(TargetAimPoseSource* self, f32 dt);
void GetAimRotation(TargetAimPoseSource* self, f32 lead, Mat3* rot, Vec4* spin);

extern PaddedQuadratic g_defaultAimYawCurve;
extern ValueRange g_defaultAimYawLimits;
extern PaddedQuadratic g_defaultAimPitchCurve;
extern ValueRange g_defaultAimPitchLimits;

#endif
