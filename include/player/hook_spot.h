// SPDX-License-Identifier: CC0-1.0
// The functions of hook_spot.cpp.
#ifndef HOOK_SPOT_H
#define HOOK_SPOT_H

#include "common.h"

struct BufferedStream;
struct Camera;
struct DrawForwardingCollider;
struct DrawForwardingObject;
struct FadedTransform;
struct HookSpot;

void InitHookSpot(HookSpot* self);
void LoadHookSpot(HookSpot* self, BufferedStream* stream);
void ForwardColliderDraw(DrawForwardingCollider* self, Camera* camera, FadedTransform* transform);
void ForwardPlacedObjectDraw(DrawForwardingObject* self, Camera* camera, FadedTransform* transform);

#endif
