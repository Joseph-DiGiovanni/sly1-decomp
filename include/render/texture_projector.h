// SPDX-License-Identifier: CC0-1.0
// A texture projector: throws an image from a placed object onto the model parts in front of it. Sly's
// drop shadow is one (a shadow image, straight down, smaller the higher he is), and a few levels hang
// one on a placed object to throw a patterned light. EnsureProjector takes one from
// World::projectorPool for PlacedObject::projector, and World::projectors lists those in use.
//
// It covers a slab of space along its direction, from nearDistance to farDistance, a square of
// nearHalfWidth to each side at the near end and farHalfWidth at the far end.
#ifndef TEXTURE_PROJECTOR_H
#define TEXTURE_PROJECTOR_H

#include "objects/placed_object.h"
#include "math/shapes.h"

struct Collider;
struct Vec4;
struct World;
struct ShadowCaster; // shadow_caster.h
struct Material;
struct PacketCopy;

// The quadwords a projector's draw packet is built in (TextureProjector::packet).
#define PROJECTOR_PACKET_CAPACITY 32

struct TextureProjector {
    Material* image;        // the image it throws: a shadow or a light (its kind)
    f32 nearHalfWidth;      // negative while unset
    f32 farHalfWidth;       // negative while unset
    Vec4 origin;            // the object's position
    Vec4 direction;         // down, or for a light the object's own down axis
    Vec4 up;                // which way the image's top points
    f32 nearDistance;       // from origin, along direction
    f32 farDistance;
    Vec4 boundsCenter;      // a sphere around the slab, centered on its axis
    f32 boundsRadius;
    Mat4A viewProjection;   // from the world to the image's texture coordinates
    s32 shadowCasterId;     // the object shadowCaster is found by when its owner starts, or OBJECT_ID_NONE
    ShadowCaster* shadowCaster; // draws its model into the image; null for the image as it is
    TextureProjector* next; // in World::projectors
    u8 reserved[4];
    s32 packetQuadwords;    // the size of packet; 0 while it has to be built again
    Quad16 packet[PROJECTOR_PACKET_CAPACITY]; // the draw packet, sent by reference
    PacketCopy* imageCopy;  // the image's GS set-up in packet, for an image loaded in some areas only
};

typedef char check_TextureProjector[sizeof(TextureProjector) == 0x2E0 ? 1 : -1];

void InitTextureProjector(TextureProjector* self);
void PrepareTextureProjector(TextureProjector* self);
void InvalidateTextureProjectorPacket(TextureProjector* self);
void UpdateTextureProjectorBounds(TextureProjector* self);
void SetTextureProjectorImage(TextureProjector* self, s32 key);
s32 HasTextureProjectorSize(TextureProjector* self);
void SetTextureProjectorNearHalfWidth(TextureProjector* self, f32 halfWidth);
void SetTextureProjectorFarHalfWidth(TextureProjector* self, f32 halfWidth);
void SetTextureProjectorPosition(TextureProjector* self, Vec4* position);
void SetTextureProjectorDirection(TextureProjector* self, Vec4* direction);
void SetTextureProjectorNearDistance(TextureProjector* self, f32 distance);
void SetTextureProjectorFarDistance(TextureProjector* self, f32 distance);
void SetTextureProjectorAngle(TextureProjector* self, f32 angle);
void SetTextureProjectorUp(TextureProjector* self, const Vec4* up);
s32 DoesTextureProjectorAffectPart(TextureProjector* self, u32 partFlags);
s32 IsTextureProjectorSurface(void* context, Collider* collider);
void UpdateTextureProjector(TextureProjector* self, f32 dt);
void BuildTextureProjectorPacket(TextureProjector* self);
void QueueTextureProjectorPacket(TextureProjector* self);
s32 DoesTextureProjectorReachSphere(TextureProjector* self, const Vec4* center, f32 radius);
void CollectTextureProjectorsInReach(World* self, const Vec4* center, s32 max, s32* outCount, TextureProjector** out,
                                     f32 radius);
extern f32 g_projectorClipMargin;

#endif
