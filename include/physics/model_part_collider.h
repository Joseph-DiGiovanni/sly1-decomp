// SPDX-License-Identifier: CC0-1.0
// The functions and globals of model_part_collider.cpp.
#ifndef MODEL_PART_COLLIDER_H
#define MODEL_PART_COLLIDER_H

#include "common.h"
#include "math/ramp_profile.h"

struct Camera;
struct ContactlessCollider;
struct FadedTransform;
struct PlacedObject;

void InitContactlessCollider(ContactlessCollider* self);
void QueueModelPartDraws(PlacedObject* self, Camera* cam, FadedTransform* transform);

extern RampProfile g_partFadeRamp;

#endif
