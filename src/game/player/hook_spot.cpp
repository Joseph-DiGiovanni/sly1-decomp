// SPDX-License-Identifier: CC0-1.0
// The hook spot (HookSpot, aim_spot.h), which Sly's cane hooks on to, and the draw methods of the two
// classes that draw as the class above them does (draw_forwarding_collider.h, draw_forwarding_object.h).
#include "common.h"
#include "player/aim_spot.h"
#include "player/attack_kind.h"
#include "physics/draw_forwarding_collider.h"
#include "objects/draw_forwarding_object.h"
#include "math/math_constants.h"
#include "audio/sound_effect_id.h"
#include "world/transform_object.h"
#include "physics/collider.h"
#include "objects/placed_object.h"
#include "player/hook_spot.h"

// Sets up a hook. None of Sly's attacks finds it, only his cane reaching out, and he can leap to it from any height.
void InitHookSpot(HookSpot* self)
{
    InitAimSpot(self);
    self->attackMask = ATTACK_KIND_HOOK;
    self->grabSound = SOUND_EFFECT_GRAB;
    self->releaseSound = SOUND_EFFECT_RELEASE;
    self->maxHeightAbove = F32_MAX;
}

void LoadHookSpot(HookSpot* self, BufferedStream* stream)
{
    ReadTransformObject(self, stream);
}

void ForwardColliderDraw(DrawForwardingCollider* self, Camera* camera, FadedTransform* transform)
{
    DrawCollider(self, camera, transform);
}

void ForwardPlacedObjectDraw(DrawForwardingObject* self, Camera* camera, FadedTransform* transform)
{
    DrawPlacedObject(self, camera, transform);
}
