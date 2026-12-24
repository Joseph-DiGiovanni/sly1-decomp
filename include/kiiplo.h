// SPDX-License-Identifier: CC0-1.0
// The mesh of Sly's kiiplo (src/custom/kiiplo_model.cpp, which tools/kiiplo_model.py writes from art/kiiplo.glb),
// and what its material takes of the level's tables. The mesh is in the frame of his cane: x along the
// shaft, y toward the side the hook bends to; Sly's fist closes on the shaft from x 11 to 35.
#ifndef KIIPLO_H
#define KIIPLO_H

#include "common.h"
#include "shapes.h"

struct MeshUv;
struct VertexRefs;

// A triangle strip mesh, as the level data's models have them: its bounding sphere, how many of each
// it has, and the lists the vertices index.
struct KiiploStrip {
    f32 center[3];
    f32 radius;
    u8 positionCount;
    u8 normalCount;
    u8 coordCount;
    u8 vertexCount;
    const Vec3* positions;
    const Vec3* normals;
    const MeshUv* coords;
    const VertexRefs* vertices;
};

// An edge of an outline: its two ends, between the corners across from it in its two faces.
struct KiiploOutlineEdge {
    u8 firstFar;
    u8 ends[2];
    u8 secondFar;
};

struct KiiploOutline {
    u8 positionCount;
    u8 edgeCount;
    const Vec3* positions;
    const KiiploOutlineEdge* edges;
};

// The image of the kiiplo's material and its palettes, one for each pass of a lit material.
#define KIIPLO_IMAGE_WIDTH 32
#define KIIPLO_IMAGE_HEIGHT 16
#define KIIPLO_PALETTE_COUNT 3
#define KIIPLO_PALETTE_COLORS 16

extern const KiiploStrip g_kiiploStrips[];
extern const s32 g_kiiploStripCount;
extern const KiiploOutline g_kiiploOutlines[];
extern const s32 g_kiiploOutlineCount;
extern const Vec3 g_kiiploCenter;     // the bounding sphere of the whole mesh
extern const f32 g_kiiploRadius;
extern u32 g_kiiploImagePixels[KIIPLO_IMAGE_WIDTH * KIIPLO_IMAGE_HEIGHT / 8] __attribute__((aligned(16))); // 4-bit texels
extern u32 g_kiiploPalettes[KIIPLO_PALETTE_COUNT][KIIPLO_PALETTE_COLORS] __attribute__((aligned(16)));

// What the kiiplo adds to the level's tables of palettes, images and materials (LoadGraphics).
#ifdef KIIPLO
#define ADDED_PALETTE_COUNT KIIPLO_PALETTE_COUNT
#define ADDED_IMAGE_COUNT 1
#define ADDED_MATERIAL_COUNT 1
#else
#define ADDED_PALETTE_COUNT 0
#define ADDED_IMAGE_COUNT 0
#define ADDED_MATERIAL_COUNT 0
#endif

struct PlacedObjectModel;
struct PlacedObject;
struct BufferedStream;

// Adds the kiiplo's palettes, image and material after the level's own, and turns the trail it leaves silver
// (src/custom/kiiplo.cpp).
void AddKiiploMaterial(void);

// Reads an object's model as ReadPlacedObjectModel does, and replaces Sly's cane by the kiiplo
// (src/custom/kiiplo.cpp).
void ReadModelOrKiiplo(PlacedObjectModel* self, BufferedStream* stream, PlacedObject* owner);

#endif
