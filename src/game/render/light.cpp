// SPDX-License-Identifier: CC0-1.0
// The lights of the scene (Light): their setters, their frames and areas in the world, and the packet
// each lights a batch with; then the world's lights in groups: sorted, sent to VU0 and tested there for
// those that reach a sphere.
#include "common.h"
#include "render/light.h"
#include "objects/object_motion.h"
#include "world/world.h"
#include "fpu.h"
#include "objects/placed_object.h"
#include "vu0.h"
#include "render/packet_writer.h"
#include "math/scalar_math.h"
#include "world/visibility_area_tree.h"
#include "render/material.h"
#include "objects/base_object.h"
#include "camera/camera.h"
#include "math/matrix.h"
#include "system/linked_list.h"
#include "math/math_helpers.h"
#include "render/vif_writer.h"
#include "libm/cosine.h"
#include "world/global_tables.h"
#include "render/render_frame.h"
#include "libm/tangent.h"
#include "math/math_constants.h"
#include "render/vu_programs.h"
#include "libm.h"
#include "system/heap_sort.h"
#include "system/heap.h"
#include "system/word_copy.h"
#include "system/list_walk.h"
#include "sdk/dma.h"

#define LIGHT_EPSILON 0.0001f           // below this an angle, a level or a length counts as zero
#define LIGHT_SPOT_NEAR_DISTANCE 50.0f  // a spot light's near plane
#define LIGHT_SPOT_MAX_ANGLE 175.0f

// Where a light's packet puts what its microprogram needs, in the vertex packet's area for the pass:
// the color, the two quadwords of the tones' lines, then what its kind needs.
#define LIGHT_VU_COLOR VERTEX_PACKET_PASS_PARAMS_ADDR
#define LIGHT_VU_FALLOFF_LINES (VERTEX_PACKET_PASS_PARAMS_ADDR + 1)
#define LIGHT_VU_MODE_DATA (VERTEX_PACKET_PASS_PARAMS_ADDR + 3)
#define LIGHT_VU_POINT_POSITION (LIGHT_VU_MODE_DATA + 1)
#define LIGHT_VU_SPOT_DIRECTION (LIGHT_VU_MODE_DATA + 2)
#define LIGHT_VU_SPOT_VIEW (LIGHT_VU_MODE_DATA + 3)

// Sets up a light: directional, 200 to 2000 far, 60 degrees wide.
void InitLight(Light* self)
{
    ForceGroupOn(self);
    self->kind = LIGHT_KIND_DIRECTIONAL;
    self->direction = g_unitZVector;
    self->upVector = g_unitYVector;
    self->range.fullAt = 200.0f;
    self->range.zeroAt = 2000.0f;
    self->midAngle = 240.0f;
    self->brightAngle = 180.0f;
    self->darkAngle = 180.0f;
    self->outerAngle = 60.0f;
    UpdateLightConeTangents(self);
    InitPlacedObject(self);
}

// Computes the light's world frame, then its packet and the areas it reaches, which depend on it.
void ComputeLightWorldFrame(Light* self)
{
    ComputePlacedObjectWorldFrame(self);
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Takes the light off the world's list.
void RemoveLightFromWorldList(Light* self)
{
    RemoveFromList(&self->world->lights, self);
    NoteStaticLightChange(self);
}

// Puts the light on the world's list.
void AddLightToWorldList(Light* self)
{
    AppendToList(&self->world->lights, self);
    RecomputeObjectFrame(self);
}

// Puts the light on the world's list when it enters the live tree.
void RegisterLight(Light* self)
{
    RegisterPlacedObject(self);
    AddLightToWorldList(self);
}

// Takes the light off the world's list when it leaves the live tree.
void UnregisterLight(Light* self)
{
    UnregisterPlacedObject(self);
    RemoveLightFromWorldList(self);
}

// Makes the light a copy of another. It keeps its own place in the world's list, and leaves the list for the
// copy when it turns static or dynamic, so that what it lit is lit again.
void CopyLight(Light* self, Light* other)
{
    s32 changed = IsObjectAttached(self) && self->dynamic != other->dynamic;
    if (changed) {
        RemoveLightFromWorldList(self);
    }
    LightListLink keep = self->listLink;
    CopyPlacedObject(self, other);
    self->listLink = keep;
    if (changed) {
        AddLightToWorldList(self);
    }
}

// The line y = intercept + slope * x through two points; level at y0 when the x's are the same.
void FitLineThroughPoints(f32 x0, f32 y0, f32 x1, f32 y1, f32* intercept, f32* slope)
{
    if (AreFloatsNearlyEqual(x0, x1, LIGHT_EPSILON)) {
        *slope = 0.0f;
        *intercept = y0;
    } else {
        *slope = (y1 - y0) / (x1 - x0);
        *intercept = y0 - *slope * x0;
    }
}

// The curve y = offset + scale / x through two points; level at y0 when there is none.
void FitReciprocalThroughPoints(f32 x0, f32 y0, f32 x1, f32 y1, f32* offset, f32* scale)
{
    if (AreFloatsNearlyEqual(x0, x1, LIGHT_EPSILON) || fabsf(x0) < LIGHT_EPSILON || fabsf(x1) < LIGHT_EPSILON) {
        *scale = 0.0f;
        *offset = y0;
        return;
    }
    *scale = x0 * x1 * (y1 - y0) / (x0 - x1);
    *offset = y0 - *scale / x0;
}

// The line of a falloff: 1 at fullAt, 0 at zeroAt.
void FitFalloffLine(LightFalloff* self, f32* intercept, f32* slope)
{
    FitLineThroughPoints(self->fullAt, 1.0f, self->zeroAt, 0.0f, intercept, slope);
}

// The line of a tone between two angles in degrees, each with its level from 0 to 255: over cos + cos^3 of
// half the angle, which the lighting microprograms compute.
void FitLineThroughAngleSamples(f32 angle0, f32 level0, f32 angle1, f32 level1, f32* intercept, f32* slope)
{
    f32 sample0 = Cosine(angle0 * HALF_RADIANS_PER_DEGREE);
    sample0 += sample0 * sample0 * sample0;
    f32 sample1 = Cosine(angle1 * HALF_RADIANS_PER_DEGREE);
    sample1 += sample1 * sample1 * sample1;
    FitLineThroughPoints(sample0, level0 * LEVEL_255_TO_UNIT, sample1, level1 * LEVEL_255_TO_UNIT, intercept, slope);
}

// When the light is static, makes the parts collect their cached lighting again.
void NoteStaticLightChange(Light* self)
{
    if (self->dynamic == 0) {
        g_lightingChangeFrame = g_frameCount;
    }
}

// One number for each falloff of a spot: across a square one's two directions, across a round one, and with the
// distance.
struct SpotFalloffs {
    f32 sideX;
    f32 sideY;
    f32 round;
    f32 range;
};

// The lines of a spot's falloffs (FitFalloffLine), as its microprogram takes them.
struct SpotFalloffLines {
    SpotFalloffs intercepts;
    SpotFalloffs slopes;
};

// Computes the planes of a spot's volume from its frame.
static inline void UpdateSpotPlanes(Light* self)
{
    BuildFrustumSideNormals(&self->basis, self->planes, self->tangentX, self->tangentY);
    for (s32 i = 0; i < LIGHT_PLANE_SIDE_COUNT; i++) {
        self->planes[i].w = -Vu0::ToFloat(Vu0::Dot(Vu0::Vec::Of(self->worldPos), Vu0::Vec::Of(self->planes[i])));
    }
    Vec4& far = self->planes[LIGHT_PLANE_FAR];
    Vec4& near = self->planes[LIGHT_PLANE_NEAR];
    far = self->basis.r[0];
    far.w = -self->range.zeroAt - Vu0::ToFpuFloat(Vu0::Dot(Vu0::Vec::Of(self->worldPos), Vu0::Vec::Of(far)));
    Vu0::Q(near) = Vu0::MulX(Vu0::Q(self->basis.r[0]), Vu0::ScalarInGpr(-1.0f));
    near.w = LIGHT_SPOT_NEAR_DISTANCE - Vu0::ToFloat(Vu0::Dot(Vu0::Vec::Of(self->worldPos), Vu0::Vec::Of(near)));
}

// Finds the brightest tone the light gives, one whose width and level are not zero.
static inline void UpdateBrightestTone(Light* self)
{
    if (self->brightAngle > LIGHT_EPSILON && self->hsv.z > LIGHT_EPSILON) {
        self->brightestTone = LIGHT_TONE_BRIGHT;
    } else if (self->midAngle > LIGHT_EPSILON && self->midLevel > LIGHT_EPSILON) {
        self->brightestTone = LIGHT_TONE_MID;
    } else {
        self->brightestTone = LIGHT_TONE_DARK;
    }
}

// The lines of the three tones, each at its LightTone. The fourth of each is not set.
struct ToneLines {
    f32 slopes[4];
    f32 intercepts[4];
};

// Rebuilds the packet that lights a batch, and the spot's volume, after any change.
void RebuildLightPacket(Light* self)
{
    VifWriter writer;
    NoteStaticLightChange(self);
    UpdateBrightestTone(self);

    // The color at full strength; the bright tone's level carries its value.
    UsePacketBufferMemory(&writer, LIGHT_PACKET_CAPACITY, self->packet);
    Vec4 color;
    if (self->hsv.z > LIGHT_EPSILON) {
        ConvertHsv255ToRgb255(&self->hsv, &color);
        Vu0::Q(color) = Vu0::MulX(Vu0::Q(color), Vu0::Scalar(1.0f / self->hsv.z));
    } else {
        Vu0::Q(color) = Vu0::Zero();
    }
    WriteVifUnpack(&writer, VIF_UNPACK_V4_32, 1, &color, LIGHT_VU_COLOR);

    // The tones' lines, dark, middle and bright: the slopes, then the intercepts.
    ToneLines lines;
    FitLineThroughAngleSamples(self->brightAngle, 0.0f, 0.0f, self->hsv.z,
                               &lines.intercepts[LIGHT_TONE_BRIGHT], &lines.slopes[LIGHT_TONE_BRIGHT]);
    FitLineThroughAngleSamples(self->midAngle, 0.0f, 0.0f, self->midLevel,
                               &lines.intercepts[LIGHT_TONE_MID], &lines.slopes[LIGHT_TONE_MID]);
    FitLineThroughAngleSamples(360.0f - self->darkAngle, 0.0f, 360.0f, self->darkLevel,
                               &lines.intercepts[LIGHT_TONE_DARK], &lines.slopes[LIGHT_TONE_DARK]);
    WriteVifUnpack(&writer, VIF_UNPACK_V4_32, 2, &lines, LIGHT_VU_FALLOFF_LINES);

    switch (self->kind) {
    case LIGHT_KIND_DIRECTIONAL: {
        Vec4 dir;
        TransformDirectionBetweenFrames(self, NULL, &self->direction, &dir);
        WriteVifUnpack(&writer, VIF_UNPACK_V3_32, 1, &dir, LIGHT_VU_MODE_DATA);
        WriteVifMscal(&writer, g_directionalLightProgram);
        break;
    }
    case LIGHT_KIND_POINT: {
        f32 reciprocal[2];
        FitReciprocalThroughPoints(self->range.fullAt, 1.0f, self->range.zeroAt, 0.0f, &reciprocal[0], &reciprocal[1]);
        WriteVifUnpack(&writer, VIF_UNPACK_V2_32, 1, reciprocal, LIGHT_VU_MODE_DATA);
        WriteVifUnpack(&writer, VIF_UNPACK_V3_32, 1, &self->worldPos, LIGHT_VU_POINT_POSITION);
        WriteVifMscal(&writer, g_pointLightProgram);
        break;
    }
    case LIGHT_KIND_SPOT_SQUARE:
    case LIGHT_KIND_SPOT_ROUND: {
        Vec4 dir;
        Vec4 up;
        TransformDirectionBetweenFrames(self, NULL, &self->direction, &dir);
        // The frame's x points along the beam, away from the light.
        Vu0::Q(dir) = Vu0::Negate(Vu0::Q(dir));
        TransformDirectionBetweenFrames(self, NULL, &self->upVector, &up);
        BuildBasisFromXAndZHint(&dir, &up, &self->basis);
        UpdateSpotPlanes(self);
        Mat4A proj;
        Mat4A view;
        BuildProjectionMatrix(&proj, 1.0f / self->tangentX, 1.0f / self->tangentY, 0.0f, 0.0f,
                              LIGHT_SPOT_NEAR_DISTANCE, self->range.zeroAt);
        BuildViewProjectionMatrix(&self->worldPos, &self->basis, &proj, &view);
        // The packet takes the direction toward the light again.
        Vu0::Q(dir) = Vu0::MulX(Vu0::Q(dir), Vu0::ScalarInGpr(-1.0f));
        SpotFalloffLines falloffs;
        if (self->kind == LIGHT_KIND_SPOT_SQUARE) {
            FitFalloffLine(&self->squareFalloffX, &falloffs.intercepts.sideX, &falloffs.slopes.sideX);
            FitFalloffLine(&self->squareFalloffY, &falloffs.intercepts.sideY, &falloffs.slopes.sideY);
            falloffs.intercepts.round = 1.0f;
            falloffs.slopes.round = 0.0f;
        } else {
            falloffs.intercepts.sideX = 1.0f;
            falloffs.slopes.sideX = 0.0f;
            falloffs.intercepts.sideY = 1.0f;
            falloffs.slopes.sideY = 0.0f;
            FitFalloffLine(&self->roundFalloff, &falloffs.intercepts.round, &falloffs.slopes.round);
        }
        FitFalloffLine(&self->range, &falloffs.intercepts.range, &falloffs.slopes.range);
        WriteVifUnpack(&writer, VIF_UNPACK_V4_32, 2, &falloffs, LIGHT_VU_MODE_DATA);
        WriteVifUnpack(&writer, VIF_UNPACK_V3_32, 1, &dir, LIGHT_VU_SPOT_DIRECTION);
        WriteVifUnpack(&writer, VIF_UNPACK_V4_32, 4, &view, LIGHT_VU_SPOT_VIEW);
        WriteVifMscal(&writer, g_spotLightProgram);
        break;
    }
    }
    WriteVifFlushE(&writer);
    DetachPacketBuffer(&writer, &self->packetSize, NULL);
}

// Sets the light's kind. A directional light lights everything, so it never sleeps with its group.
void SetLightKind(Light* self, s32 kind)
{
    self->kind = kind;
    if (kind == LIGHT_KIND_DIRECTIONAL) {
        ForceGroupOn(self);
    } else {
        self->groupMode = PLACED_GROUP_MODE_NEAR_CAMERA;
    }
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Sets the light's color, given in HSV.
void SetLightColor(Light* self, Vec4* hsv)
{
    self->hsv = *hsv;
    RebuildLightPacket(self);
}

// Sets the middle tone's level.
void SetLightMidLevel(Light* self, f32 level)
{
    self->midLevel = level;
    RebuildLightPacket(self);
}

// Sets the dark tone's level.
void SetLightDarkLevel(Light* self, f32 level)
{
    self->darkLevel = level;
    RebuildLightPacket(self);
}

// Sets the bright tone's width.
void SetLightBrightAngle(Light* self, f32 angle)
{
    self->brightAngle = angle;
    RebuildLightPacket(self);
}

// Sets the middle tone's width.
void SetLightMidAngle(Light* self, f32 angle)
{
    self->midAngle = angle;
    RebuildLightPacket(self);
}

// Sets the dark tone's width.
void SetLightDarkAngle(Light* self, f32 angle)
{
    self->darkAngle = angle;
    RebuildLightPacket(self);
}

// Sets the direction the light shines in; it keeps the opposite, toward the light.
void SetLightDirection(Light* self, Vec4* dir)
{
    self->propertyDirection = *dir;
    f32 length = Vu0::ToFloat(Vu0::Length(Vu0::Q(*dir)));
    if (length > LIGHT_EPSILON) {
        Vu0::Q(self->direction) = Vu0::MulX(Vu0::Q(*dir), Vu0::Scalar(-1.0f / length));
    } else {
        self->direction = g_unitZVector;
    }
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Sets whether the light moves or changes.
// Bug: a static light that turns dynamic stays in the parts' cached lighting too, which lights them twice.
void SetLightDynamic(Light* self, s32 dynamic)
{
    if (dynamic != self->dynamic) {
        self->dynamic = dynamic;
        RebuildLightPacket(self);
    }
}

// Sets the distances the light is full to and reaches zero at.
void SetLightRange(Light* self, LightFalloff* range)
{
    self->range = *range;
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Sets the spot's angle.
void SetLightOuterAngle(Light* self, f32 angle)
{
    self->outerAngle = angle;
    UpdateLightConeTangents(self);
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Sets the angle the spot is at full strength within.
void SetLightInnerAngle(Light* self, f32 angle)
{
    self->innerAngle = angle;
    UpdateLightConeTangents(self);
    RebuildLightPacket(self);
}

// Sets the vector that turns the square spot about its axis.
void SetLightUpVector(Light* self, Vec4* up)
{
    self->upVector = *up;
    RebuildLightPacket(self);
    UpdateLightAreaMask(self);
}

// Computes the spot's tangents and falloffs from its two angles.
// Bug: the round spot's falloff goes by the square of the distance from the axis, but fullAt gets the ratio's square
// root, not its square, so the light is at full strength well past the inner angle.
void UpdateLightConeTangents(Light* self)
{
    f32 outer = ClampBetween(self->outerAngle, 0.0f, LIGHT_SPOT_MAX_ANGLE);
    f32 inner = ClampBetween(self->innerAngle, 0.0f, outer);
    self->tangentX = self->tangentY = Tangent(outer * HALF_RADIANS_PER_DEGREE);
    f32 innerTangent = Tangent(inner * HALF_RADIANS_PER_DEGREE);
    self->squareFalloffX.fullAt = innerTangent / self->tangentX;
    self->squareFalloffY.fullAt = innerTangent / self->tangentY;
    self->squareFalloffY.zeroAt = self->squareFalloffX.zeroAt = 1.0f;
    self->roundFalloff.fullAt = Fpu::Sqrt(self->squareFalloffX.fullAt);
    self->roundFalloff.zeroAt = 1.0f;
}

// Finds the visibility areas a dynamic light reaches: every one when directional, else those its range or a
// sphere around the spot's cone reaches into. The mask is unused.
void UpdateLightAreaMask(Light* self)
{
    if (self->dynamic == 0) {
        return;
    }
    switch (self->kind) {
    case LIGHT_KIND_DIRECTIONAL:
        self->areaMask = VISIBILITY_ALL_AREAS;
        break;
    case LIGHT_KIND_POINT:
        FindVisibilityAreasOfSphere(self->world->visibilityAreaTree, self->range.zeroAt, &self->worldPos,
                                    &self->areaMask);
        break;
    case LIGHT_KIND_SPOT_SQUARE:
    case LIGHT_KIND_SPOT_ROUND: {
        Vec4 middle;       // the sphere's center and the cone's rim, seen from the light, with z along its axis
        Vec4 rim;
        Vec4 offset;
        Vec4 center;
        Vu0::Q(middle) = Vu0::FromFloats(0.0f, 0.0f, self->range.zeroAt * 0.5f);
        f32 tangent = Tangent(self->outerAngle * HALF_RADIANS_PER_DEGREE);
        Vu0::Q(rim) = Vu0::FromFloats(tangent * self->range.zeroAt, 0.0f, self->range.zeroAt);
        Vu0::Q(offset) = Vu0::Sub(Vu0::Q(rim), Vu0::Q(middle));
        f32 radius = Vu0::ToFpuFloat(Vu0::Length(Vu0::Q(offset)));
        Vu0::Q(offset) = Vu0::MulX(Vu0::Q(self->axis), Vu0::Scalar(self->range.zeroAt * 0.5f));
        Vu0::Q(center) = Vu0::Add(Vu0::Q(self->worldPos), Vu0::Q(offset));
        FindVisibilityAreasOfSphere(self->world->visibilityAreaTree, radius, &center, &self->areaMask);
        break;
    }
    }
}

// Sets the levels of the middle and the dark tone together.
void SetLightMidAndDarkLevels(Light* self, f32 level)
{
    SetLightMidLevel(self, level);
    SetLightDarkLevel(self, level);
}

// The light's middle level property.
void GetLightMidLevel(Light* self, f32* level)
{
    *level = self->midLevel;
}

// Sets the light's color, given in RGB from 0 to 255.
void SetLightColorRgb(Light* self, Vec4* rgb)
{
    Vec4 hsv;
    ConvertRgb255ToHsv255(rgb, &hsv);
    SetLightColor(self, &hsv);
}

// The light's color in RGB, from 0 to 255.
void GetLightColorRgb(Light* self, Vec4* rgb)
{
    ConvertHsv255ToRgb255(&self->hsv, rgb);
}

#define SORTED_LIGHT_CAPACITY 256
#define LIGHT_GROUP_CAPACITY 16
#define LIGHT_GROUP_MAX_LIGHTS 16
#define LIGHT_POINT_SLOTS 1         // the VU0 quadwords of a point light
#define LIGHT_SPOT_SLOTS LIGHT_PLANE_COUNT // the VU0 quadwords of a spot light's planes
#define LIGHT_PACKET_QUADWORDS 258  // room for 255 quadwords of lights, and the tags around them

// The VU0 light tests: the register that holds the sphere (its center, and the radius in w), the one
// a test leaves its mask in, a bit for each light of the group that reaches the sphere, and the
// start of the test for each kind of light.
enum {
    LIGHT_TEST_SPHERE_VF = 31,
    LIGHT_TEST_MASK_VI = 2,
    LIGHT_TEST_POINT_PROGRAM = 0x60,
    LIGHT_TEST_SPOT_PROGRAM = 0x168,
};
// The mask of a group of directional lights, which reach every sphere.
#define LIGHT_TEST_ALL_PASS 0xFFFF

// A run of up to LIGHT_GROUP_MAX_LIGHTS lights in g_sortedLights that VU0 tests together.
struct LightGroup {
    Light** lights;
    s32 count;
    s32 flags;              // LightGroupFlag bits
    u16 kind;               // LightKind, a round spot light's as a square one's
    s16 firstSlot;          // its first quadword in VU0 memory
};

// The last frame in which a light that is not dynamic, or the world's ambient light, changed. What was lit before it
// is lit again.
s32 g_lightingChangeFrame = 0;
s32 g_hasDynamicLights = 0;
Light* g_sortedLights[SORTED_LIGHT_CAPACITY] = { NULL };
s32 g_lightGroupCount = 0;
LightGroup g_lightGroups[LIGHT_GROUP_CAPACITY] = {};

// Sort comparison of pointers to lights: lights that can share a group come out next to each other.
s32 CompareLightsForGrouping(void* a, void* b)
{
    Light* first = *(Light**)a;
    Light* second = *(Light**)b;
    s32 difference = first->dynamic - second->dynamic;
    if (difference != 0) {
        return difference;
    }
    difference = first->skipsSkinned - second->skipsSkinned;
    if (difference != 0) {
        return difference;
    }
    difference = ((first->flags & PLACED_FLAG_FROZEN) != 0) - ((second->flags & PLACED_FLAG_FROZEN) != 0);
    if (difference != 0) {
        return difference;
    }
    return first->kind - second->kind;
}

// Sorts the world's lights into groups of one kind and the same flags, and sends VU0 each light's
// position or planes, for CollectLightsForSphere.
// Bug: the packet has room for 255 quadwords of lights (a spot light takes 6, a point light 1), and more are written
// past its end. When the groups run out, the lights left over are written too, past the space reserved for the grouped
// ones.
void UploadLightVolumes(World* world)
{
    s32 count = 0;
    s32 slots = 0;
    LightGroup* group = NULL;
    Light* light;
    // Collect the lights, and put those that can share a group next to each other.
    SimpleListWalk<Light> walk;
    for (light = walk.First(&world->lights); light && count < ARRAY_COUNT(g_sortedLights);
         light = walk.Next(light->nextLight)) {
        g_sortedLights[count++] = light;
    }
    HeapSortRecords(g_sortedLights, count, sizeof(g_sortedLights[0]), CompareLightsForGrouping);
    g_lightGroupCount = 0;
    g_hasDynamicLights = 0;

    // Make the groups, and count the quadwords their volumes take in VU0 memory.
    s32 i;
    for (i = 0; i < count; i++) {
        light = g_sortedLights[i];
        s32 kind = light->kind;
        if (kind == LIGHT_KIND_SPOT_ROUND) {
            kind = LIGHT_KIND_SPOT_SQUARE;
        }
        s32 flags = 0;
        if (light->dynamic == 0) {
            flags |= LIGHT_GROUP_STATIC;
        }
        if (light->skipsSkinned != 0) {
            flags |= LIGHT_GROUP_SKIPS_SKINNED;
        }
        if ((light->flags & PLACED_FLAG_FROZEN) != 0) {
            flags |= LIGHT_GROUP_FROZEN;
        }
        if (group && group->count < LIGHT_GROUP_MAX_LIGHTS && group->kind == kind && group->flags == flags) {
            group->count++;
        } else {
            if (g_lightGroupCount >= ARRAY_COUNT(g_lightGroups)) {
                break;
            }
            group = &g_lightGroups[g_lightGroupCount++];
            group->flags = flags;
            group->count = 1;
            group->kind = kind;
            group->lights = &g_sortedLights[i];
            group->firstSlot = slots;
            if (light->dynamic != 0) {
                g_hasDynamicLights = 1;
            }
        }
        switch (kind) {
        case LIGHT_KIND_POINT:
            slots += LIGHT_POINT_SLOTS;
            break;
        case LIGHT_KIND_SPOT_SQUARE:
            slots += LIGHT_SPOT_SLOTS;
            break;
        }
    }

    // Send the lights to VU0 in one packet and wait for it.
    VifWriter writer;
    s32 unpackSize;
    u8* out;
    PushBackMemoryMark();
    AllocateBackPacketBuffer(&writer, LIGHT_PACKET_QUADWORDS);
    BeginDmaTag(&writer);
    ReserveVifUnpack(&writer, VIF_UNPACK_V4_32, slots, 0, &unpackSize, &out);
    for (i = 0; i < count; i++) {
        light = g_sortedLights[i];
        switch (light->kind) {
        case LIGHT_KIND_POINT: {
            // A point light as VU0 takes it: its position negated, and its range in w.
            Vec4 position;
            position.x = -light->worldPos.x;
            position.y = -light->worldPos.y;
            position.z = -light->worldPos.z;
            position.w = light->range.zeroAt;
            CopyWords(out, &position, sizeof(position) / sizeof(u32));
            out += sizeof(position);
            break;
        }
        case LIGHT_KIND_SPOT_SQUARE:
        case LIGHT_KIND_SPOT_ROUND:
            CopyWords(out, light->planes, sizeof(light->planes) / sizeof(u32));
            out += sizeof(light->planes);
            break;
        }
    }
    AddDmaEndTag(&writer);
    SubmitPacketBuffer(&writer, g_vif0Channel);
    WaitDmaChannel(g_vif0Channel, DMA_WAIT_BLOCK, 0);
    PopBackMemoryMark();
}

// Finds the lights that reach a sphere, up to maxLights of them, among the groups that have no flag
// beyond allowedFlags. The outputs receive the lights, how many they are, and how many of
// those are not dynamic. Returns the brightest tone any of them has, at least the middle one where the world has
// ambient light in it. VU0 tests one group while the lights of the previous one are taken, so the loop runs once
// more after the last group.
s32 CollectLightsForSphere(World* world, const Vec4* center, f32 radius, u32 allowedFlags, s32 maxLights,
                           s32* staticCount, s32* outCount, Light** out)
{
    u32 excludedFlags = ~allowedFlags;
    s32 found = 0;
    s32 foundStatic = 0;
    LightGroup* previous = NULL;
    s32 brightestTone = (world->ambientMidLevel != 0.0f) ? LIGHT_TONE_MID : LIGHT_TONE_DARK;
    Vec4 sphere = *center;
    sphere.w = radius;
    Vu0::LoadVf<LIGHT_TEST_SPHERE_VF>(&sphere);
    for (s32 i = 0; i < g_lightGroupCount + 1; i++) {
        LightGroup* group;      // not set on the last pass, after which previous is not read
        u32 mask;
        if (i == g_lightGroupCount) {
            mask = Vu0::ReadViWait<LIGHT_TEST_MASK_VI>();
        } else {
            group = &g_lightGroups[i];
            if (group->flags & excludedFlags) {
                continue;
            }
            mask = Vu0::NextLightGroup((u16)group->firstSlot, group->count);
            switch (group->kind) {
            case LIGHT_KIND_DIRECTIONAL:
                Vu0::MoveToVi<LIGHT_TEST_MASK_VI>(LIGHT_TEST_ALL_PASS);
                break;
            case LIGHT_KIND_POINT:
                Vu0::CallMs<LIGHT_TEST_POINT_PROGRAM>();
                break;
            case LIGHT_KIND_SPOT_SQUARE:
                Vu0::CallMs<LIGHT_TEST_SPOT_PROGRAM>();
                break;
            }
        }
        // The mask read now is the previous group's: its first light has the highest bit.
        if (previous) {
            s32 bit = 1 << previous->count;
            for (s32 index = 0; index < previous->count; index++) {
                bit >>= 1;
                if ((mask & bit) && found < maxLights) {
                    Light* light = previous->lights[index];
                    out[found++] = light;
                    brightestTone = MaxInt(brightestTone, light->brightestTone);
                    if (previous->flags & LIGHT_GROUP_STATIC) {
                        foundStatic++;
                    }
                }
            }
        }
        previous = group;
    }
    *outCount = found;
    if (staticCount) {
        *staticCount = foundStatic;
    }
    return brightestTone;
}
