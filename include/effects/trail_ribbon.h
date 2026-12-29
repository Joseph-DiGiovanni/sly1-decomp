// SPDX-License-Identifier: CC0-1.0
// The functions and globals of trail_ribbon.cpp.
#ifndef TRAIL_RIBBON_H
#define TRAIL_RIBBON_H

#include "common.h"
#include "math/point2.h"

struct Camera;
struct DeferredRequest;
struct Mat3;
struct TrailRing;
struct Vec4;

void ResetTrailRing(TrailRing* self);
void AddTrailPoint(TrailRing* self, Vec4* pos, Mat3* rot, s32 breakTrail, f32 spinRate, f32 dt);
void QueueTrailRibbonDraw(TrailRing* self, Camera* camera);
void DrawTrailRibbon(DeferredRequest* request);

extern Point2 g_trailOuterTexCoord;
extern Point2 g_trailInnerTexCoord[2];

#endif
