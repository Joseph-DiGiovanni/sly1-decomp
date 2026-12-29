// SPDX-License-Identifier: CC0-1.0
// The functions and globals of robo_falcon.cpp.
#ifndef ROBO_FALCON_H
#define ROBO_FALCON_H

#include "common.h"
#include "objects/object_link.h"
#include "math/ramp_profile.h"

struct PathCurveObject;
struct RoboFalcon;

void InitRoboFalcon(RoboFalcon* self);
void StartRoboFalcon(RoboFalcon* self);
void UpdateRoboFalcon(RoboFalcon* self, f32 dt);
void MoveRoboFalcon(RoboFalcon* self, f32 dt, s32 parentMoved);
void SetRoboFalconPath(RoboFalcon* self, PathCurveObject* path, f32 duration);

extern ObjectLink g_roboFalconLinks[];
extern f32 g_roboFalconNearEndTime;
extern f32 g_roboFalconHitRange;
extern RampProfile g_roboFalconRotationRamp;

#endif
