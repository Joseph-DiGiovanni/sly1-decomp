// SPDX-License-Identifier: CC0-1.0
// The functions of volume_tree.cpp.
#ifndef VOLUME_TREE_H
#define VOLUME_TREE_H

#include "common.h"

struct BufferedStream;
struct FaceTreeNode;
struct FaceTreePlane;
struct Vec4;

void ReadVolumeTree(BufferedStream* stream, s32* planeCountOut, FaceTreePlane** planesOut, s32* nodeCountOut,
                    FaceTreeNode** nodesOut);
s32 IsPointInsideFaceTree(FaceTreeNode* self, Vec4* point);

#endif
