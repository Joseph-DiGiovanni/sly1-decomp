// SPDX-License-Identifier: CC0-1.0
// The functions and globals of ik_solver.cpp.
#ifndef IK_SOLVER_H
#define IK_SOLVER_H

#include "common.h"

struct PlacedObject;

void SolveTwoBoneChain(PlacedObject* self);
extern const f32 g_unusedChainLowestFloat0;
extern const f32 g_unusedChainLowestFloat1;

#endif
