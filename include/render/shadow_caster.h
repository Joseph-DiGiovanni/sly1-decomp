// SPDX-License-Identifier: CC0-1.0
// A shadow caster, the model that casts Sly's shadow: it is drawn from the light into a texture
// (BuildShadowPackets), which a projector (texture_projector.h) projects onto the ground.
#ifndef SHADOW_CASTER_H
#define SHADOW_CASTER_H

#include "objects/placed_object.h"
#include "math/shapes.h"

struct Camera;
struct DeferredRequest;
struct FadedTransform;
struct TextureProjector;

struct ShadowCaster : PlacedObject {
    TextureProjector* targetProjector; // projects its texture; without one the caster is not drawn
    s32 beginPacketQwc;     // the packet sent before its parts are drawn
    u8* beginPacket;
    s32 softenPacketQwc;    // the packet sent after them
    u8* softenPacket;
    u8 reserved[12];
};

typedef char check_ShadowCaster[sizeof(ShadowCaster) == 0x2F0 ? 1 : -1];

void InitShadowCaster(ShadowCaster* self);
void BuildShadowPackets(ShadowCaster* self, TextureProjector* projector);
void QueueShadowCasterDraw(ShadowCaster* self, Camera*, FadedTransform* transform);
void DrawShadowCasterParts(DeferredRequest* self);

extern Mat4A g_unitSquareToClipMatrix;

#endif
