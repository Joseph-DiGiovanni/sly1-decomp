// SPDX-License-Identifier: CC0-1.0
// The functions and globals of face_tree.cpp.
#ifndef FACE_TREE_H
#define FACE_TREE_H

#include "common.h"
#include "physics/collider.h"
#include "physics/mesh_collision.h"

struct ColliderSpan;
struct CollisionMesh;
struct FaceTreeNode;
struct MeshTree;
struct Vec4;

s32 CollectFaceTreeSpans(FaceTreeNode* root, Vec4* segStart, Vec4* segEnd, s32* groups, s32 max, ColliderSpan* spans);
s32 ClassifySphereInFaceTree(FaceTreeNode* node, Vec4* center, f32 radius, FaceTreeNode** output);
FaceTreeNode* FindFaceTreeNodeForPoint(Vec4* pos, FaceTreeNode* node);
void CloneFaceTree(CollisionMesh* mesh, MeshTree* src, CollisionMesh* copy, MeshTree* dst);

extern MeshFace g_faceTreeOutsideFace;
extern MeshFace g_faceTreeInsideFace;
extern FaceTreeNode g_faceTreeOutsideNode;
extern FaceTreeNode g_faceTreeInsideNode;

#endif
