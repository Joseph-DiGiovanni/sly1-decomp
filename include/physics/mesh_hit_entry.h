// SPDX-License-Identifier: CC0-1.0
// A place where a sphere touches a collision mesh (CollectSphereMeshHits, collider_contact.cpp).
#ifndef MESH_HIT_ENTRY_H
#define MESH_HIT_ENTRY_H

#include "common.h"
#include "objects/placed_object.h"
#include "physics/mesh_feature.h"

struct MeshHitEntry {
    Vec4 point;
    Vec4 normal;
    f32 depth;              // the gap along the normal between the sphere and the mesh; negative when they overlap
    s32 kind;               // a ContactKind (collider.h): with a face, an edge or a vertex
    MeshFeature feature;    // that face, edge or vertex
};

// What ComputeConstrainedPushOut asks of a hit: how much room value has along the hit's normal. Where that is
// negative, value is pushed until it is 0. context, center and value are the function's own arguments.
typedef f32 (*MeshHitClearanceFn)(void* context, Vec4* center, Vec4* value, MeshHitEntry* hit);

#endif
