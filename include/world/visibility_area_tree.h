// SPDX-License-Identifier: CC0-1.0
// VisibilityAreaTree: the level's visibility areas, for drawing only what the camera's area can
// see. A tree of planes splits the level into leaves, each a mask of the areas it belongs to, and a
// table holds for each area the areas seen from it. The camera keeps the mask of the leaf it is in
// (Camera::areaMask); an object keeps the mask of the areas its bounding sphere reaches, widened
// through the table (PlacedObject::visibilityMask), and is drawn while it holds every bit of the
// camera's.
#ifndef VISIBILITY_AREA_TREE_H
#define VISIBILITY_AREA_TREE_H

#include "objects/base_object.h"
#include "u128.h"

struct BufferedStream;
struct Vec4;
struct PlaneNode;       // plane_node.h

// The mask of every area. In a level without areas the camera and every object have it.
#define VISIBILITY_ALL_AREAS 0x0FFFFFFF

struct VisibilityAreaTree : BaseObject {
    s32 nodeCount;
    PlaneNode* root;        // the tree's nodes, the root first
    s32 areaCount;
    s32* visibleAreas;      // for each area, the mask of the areas seen from it
};

typedef char check_VisibilityAreaTree[sizeof(VisibilityAreaTree) == 0x44 ? 1 : -1];

void InitVisibilityAreaTree(VisibilityAreaTree* self);
void LoadVisibilityAreaTree(VisibilityAreaTree* self, BufferedStream* stream);
s32 AddSeenVisibilityAreas(VisibilityAreaTree* self, s32 areas);
void CollectVisibilityAreasBelowNode(VisibilityAreaTree* self, sptr node, u128 center, f32 radius, s32* out);
void FindVisibilityAreasOfSphere(VisibilityAreaTree* self, f32 radius, Vec4* center, s32* out);
void FindVisibilityAreasAtPoint(VisibilityAreaTree* self, Vec4* point, s32* out);

#endif
