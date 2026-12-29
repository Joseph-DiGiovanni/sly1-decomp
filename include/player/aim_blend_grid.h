// SPDX-License-Identifier: CC0-1.0
// The aim blend grid (AimBlendGrid): the poses of Sly reaching out with his cane, by where the cane's
// tip ends up. The level data gives the tip's position for the blends at a grid of points
// (left to right, low to high, and four levels), cells of four neighboring points, and a plane tree
// that finds the cell a point is in. Aiming at a point first limits it to the grid (LimitPointToAimGrid)
// and then blends the poses of its cell's corners (BlendAimGridCell).
#ifndef AIM_BLEND_GRID_H
#define AIM_BLEND_GRID_H

#include "objects/base_object.h"
#include "animation/animation.h"  // Animation, BlendAnimation
#include "physics/collider.h"  // CollisionMesh

struct AimSpot;
struct BufferedStream;
struct PathCurveObject;
struct Player;
struct TransformObject;
struct Vec4;
struct PlacedObject;

// A cell of the grid, a tetrahedron: its corners' indices among the grid's points.
#define AIM_GRID_CELL_CORNER_COUNT 4
struct AimGridCell { s32 corner[AIM_GRID_CELL_CORNER_COUNT]; };

// A node of the grid's plane tree: the mesh face whose plane splits space, and the child nodes
// behind and in front of it (0 where that side ends in a cell or outside the grid, AimPlaneLeaves).
struct AimPlaneNode { MeshFace* face; AimPlaneNode* behind; AimPlaneNode* front; };
// The cells a node's two sides end in where they have no child node; 0 outside the grid.
struct AimPlaneLeaves { AimGridCell* behindCell; AimGridCell* frontCell; };

// The poses a grid blends: left, middle and right, by low and high, by the four levels.
#define AIM_GRID_SLOT_COUNT 24

// The weights of the poses at a grid point.
struct AimGridPointWeights {
    s32 id;                 // unused
    f32 weights[AIM_GRID_SLOT_COUNT];
};

// AimGridSlot::keyRanges: the parts of a clip, between its two markers.
enum AimGridKeyRange { AIM_GRID_RANGE_FIRST_PART, AIM_GRID_RANGE_SECOND_PART, AIM_GRID_RANGE_COUNT };

// One of the poses (an item of the grid's combined blend).
struct AimGridSlot {
    f32 weight;             // its weight in the blend
    Animation* clip;
    u8 reserved[4];
    s32 id;                 // the clip's id
    BlendKeyRange keyRanges[AIM_GRID_RANGE_COUNT]; // the clip's ranges between its markers (FillBlendItemKeyRanges)
};

struct AimBlendGrid : BaseObject {
    s32 rootObjectId;       // -1 by default
    s32 aimedObjectId;      // -1 by default
    Collider* rootObject;   // the object the poses animate (Sly), whose frame the grid is in
    PlacedObject* aimedObject; // the part of it whose position the points give (the cane's tip)
    s32 unusedWordProperty; // unused
    s32 resolution;         // the steps from one pose to the next along each axis
    s32 attackMask;         // unused: the AttackKind it serves (the cane in every level)
    s32 started;            // unused: set once started
    f32 restCoordX;         // the grid coordinate of restPoint
    f32 restCoordY;
    f32 restCoordZ;
    f32 unusedSampleTime;   // unused: the time restPoint and originPoint were sampled at
    Vec4 restPoint;         // where the aimed object is there; aimed at when no point toward the target is in the grid
    s32 hasOriginCoord;     // set, originPoint has a coordinate of its own
    f32 originCoordX;
    f32 originCoordY;
    f32 originCoordZ;
    Vec4 originPoint;       // the point inside the grid that points outside are drawn back toward
    CollisionMesh mesh;     // the grid's points (verts) and the faces of its cells
    AimGridPointWeights* pointWeights; // one per point of mesh
    s32 cellCount;
    AimGridCell* cells;
    s32 nodeCount;
    s32 unusedNodeCount;    // unused: a copy of nodeCount
    AimPlaneNode* nodes;    // the plane tree, its root first
    AimPlaneLeaves* leaves; // one per node
    f32 unusedFloat;        // unused: the last float of the grid's data
    AimGridSlot slots[AIM_GRID_SLOT_COUNT];
    BlendAnimation* blendAnimation; // the poses combined
};

typedef char check_AimBlendGrid[sizeof(AimBlendGrid) == 0x3F0 ? 1 : -1];

void InitAimBlendGrid(AimBlendGrid* self);
void LoadAimBlendGrid(AimBlendGrid* self, BufferedStream* stream);
void StartAimBlendGrid(AimBlendGrid* self);
void BlendAimGridCell(AimBlendGrid* self, AimGridCell* cell, Vec4* point);
void ComputeAimGridWeights(AimBlendGrid* self, f32* out, f32 x, f32 y, f32 z);
void DecodeAimGridPointIndex(AimBlendGrid* self, s32 index, f32* x, f32* y, f32* z);
void SetAimBlendGridRestCoord(AimBlendGrid* self, f32 x, f32 y, f32 z);
void SetAimBlendGridOriginCoord(AimBlendGrid* self, f32 x, f32 y, f32 z);
void PredictTransformObjectPosition(AimBlendGrid* self, TransformObject* target, Vec4* out, f32 t);
void PredictTransformObjectInGridFrame(AimBlendGrid* self, TransformObject* target, Vec4* out, f32 t);
AimGridCell* FindAimGridCellAtPoint(AimBlendGrid* self, AimPlaneNode* node, Vec4* point);
void LimitPointToAimGrid(AimBlendGrid* self, Vec4* target, Vec4* out, AimGridCell** cellOut, f32* distOut);
void PoseAimGridAtSpot(Player* self, AimBlendGrid* grid, AimSpot* target);
void PoseAimGridAtClimbable(Player* self, AimBlendGrid* grid, PathCurveObject* path, f32* curvePos);
extern s32 g_aimBlendGridMarkers[];
extern s32 g_aimBlendGridRangeCounts[];
extern s32 g_aimBlendGridRangeOffsets[];

#endif
