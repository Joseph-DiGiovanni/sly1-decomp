// SPDX-License-Identifier: CC0-1.0
// The functions of spire_point.cpp.
#ifndef SPIRE_POINT_H
#define SPIRE_POINT_H

#include "common.h"

struct SpirePoint;

void InitSpirePoint(SpirePoint* self);
void RegisterSpirePoint(SpirePoint* self);
void UnregisterSpirePoint(SpirePoint* self);
void CopySpirePoint(SpirePoint* self, SpirePoint* src);

#endif
