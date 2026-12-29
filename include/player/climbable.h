// SPDX-License-Identifier: CC0-1.0
// The functions and globals of climbable.cpp.
#ifndef CLIMBABLE_H
#define CLIMBABLE_H

#include "common.h"
#include "objects/base_object.h"

struct Climbable;

void InitClimbableList(void);
void ClearClimbableList(void);
void InitClimbable(Climbable* self);
void RegisterClimbable(Climbable* self);
void UnregisterClimbable(Climbable* self);
void StartClimbable(Climbable* self);
void CopyClimbable(Climbable* self, Climbable* src);

extern ObjectList g_climbableList;

#endif
