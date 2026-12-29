// SPDX-License-Identifier: CC0-1.0
// FlashlightBeam: the beam of a flashlight guard, the volume he sees Sly in (IsPointInFlashlightBeam). The
// guard (flashlight_guard.cpp) finds his beam by id, aims it and sets its target scale by his squad's state
// (AimFlashlightBeam).
#ifndef FLASHLIGHT_BEAM_H
#define FLASHLIGHT_BEAM_H

#include "objects/placed_object.h"
#include "math/ramp_profile.h"

struct BufferedStream;
struct Camera;
struct FadedTransform;
struct Vec4;
struct FaceTreePlane;   // collider.h
struct FaceTreeNode;    // collider.h

struct FlashlightBeam : PlacedObject {
    s32 planeCount;
    FaceTreePlane* planes;  // the volume's planes, which the tree's nodes point to
    s32 nodeCount;
    FaceTreeNode* nodes;    // the face tree over them
    RampProfileHead scaleRamp; // how currentScale goes to targetScale
    f32 currentScale;       // the scale it has now, 1 for full size
    f32 targetScale;        // the scale its guard wants
    u8 reserved[12];
};

typedef char check_FlashlightBeam[sizeof(FlashlightBeam) == 0x300 ? 1 : -1];

void InitFlashlightBeam(FlashlightBeam* self);
void LoadFlashlightBeam(FlashlightBeam* self, BufferedStream* stream);
void UpdateFlashlightBeam(FlashlightBeam* self, f32 dt);
void DrawFlashlightBeam(FlashlightBeam* self, Camera* camera, FadedTransform* transform);
s32 IsPointInFlashlightBeam(FlashlightBeam* self, const Vec4* point);

#endif
