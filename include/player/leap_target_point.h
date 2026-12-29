// SPDX-License-Identifier: CC0-1.0
// The functions and globals of leap_target_point.cpp.
#ifndef LEAP_TARGET_POINT_H
#define LEAP_TARGET_POINT_H

#include "common.h"
#include "objects/base_object.h"

struct LeapTargetPoint;

void InitLeapTargetPointList(void);
void ClearLeapTargetPointList(void);
void RegisterLeapTargetPoint(LeapTargetPoint* self);
void UnregisterLeapTargetPoint(LeapTargetPoint* self);
void CopyLeapTargetPoint(LeapTargetPoint* self, LeapTargetPoint* src);
void StartLeapTargetPoint(LeapTargetPoint* self);

extern ObjectList g_leapTargetPointList;

#endif
