// SPDX-License-Identifier: CC0-1.0
// The functions of arrival_point.cpp.
#ifndef ARRIVAL_POINT_H
#define ARRIVAL_POINT_H

#include "common.h"

struct ArrivalPoint;
struct BufferedStream;
struct World;

ArrivalPoint* FindArrivalPoint(s32 id, s32 scopeId);
void LoadArrivalPoint(ArrivalPoint* self, BufferedStream* stream);
void CopyArrivalPoint(ArrivalPoint* self, ArrivalPoint* source);
void StartArrivalPoint(ArrivalPoint* self);
void PlacePlayerAtArrivalPoint(ArrivalPoint* self);
s32 SetArrivalPointWalkerTarget(ArrivalPoint* self, s32 isOn, s32 id, s32 graphId, s32 state);
void SetArrivalPointHeadingOffset(ArrivalPoint* self, f32 offset);
void PlacePlayerAtArrivalId(World* world, s32 id, s32 scopeId);

#endif
