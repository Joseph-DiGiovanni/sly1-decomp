// SPDX-License-Identifier: CC0-1.0
// The functions of rail.cpp.
#ifndef RAIL_H
#define RAIL_H

#include "common.h"

struct Rail;

void InitRail(Rail* self);
void RegisterRail(Rail* self);
void UnregisterRail(Rail* self);
void StartRail(Rail* self);
void CopyRail(Rail* self, Rail* src);

#endif
