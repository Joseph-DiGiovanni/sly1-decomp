// SPDX-License-Identifier: CC0-1.0
// The functions of object_fade.cpp.
#ifndef OBJECT_FADE_H
#define OBJECT_FADE_H

#include "common.h"

struct ObjectFade;
struct PlacedObject;

void StepObjectFade(ObjectFade* self, f32 dt);
ObjectFade* AddObjectFade(PlacedObject* object);
void RemoveObjectFade(ObjectFade* self);

#endif
