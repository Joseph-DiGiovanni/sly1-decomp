// SPDX-License-Identifier: CC0-1.0
// The functions of collision_mesh.cpp.
#ifndef COLLISION_MESH_H
#define COLLISION_MESH_H

#include "common.h"

struct CollisionMesh;
struct Mat4A;
struct MeshEdge;
struct MeshTree;

void ClearCollisionMesh(CollisionMesh* self);
void CopyMeshTransformed(CollisionMesh* src, const Mat4A* matrix, CollisionMesh* dst);
s32 CollectVertexEdges(CollisionMesh* mesh, MeshTree* tree, s32 vertex, s32 maxOut, MeshEdge** out);

#endif
