// SPDX-License-Identifier: CC0-1.0
// Finding a world's objects, by object id (GatherObjectsWithId, FindFirstObjectById and the others) or by
// class (GatherObjectsOfClass, FindFirstObjectOfClass). Each looks in a scope relative to the object
// asking and collects at most max objects.
#ifndef OBJECT_FINDER_H
#define OBJECT_FINDER_H

#include "common.h"
#include "objects/base_object.h"

struct BaseObject;
struct ObjectList;
struct PlacedObject;
struct World;

// The flags of the finders: a scope in the low byte, and options. The scopes of descendants, children and
// nearest do not reach into an object group from outside: neither its members nor what is under them is
// found, except the members themselves when the search is for the group's id.
enum ObjectSearchFlags {
    OBJECT_SEARCH_DESCENDANTS = 0x01,   // the asker's descendants
    OBJECT_SEARCH_CHILDREN = 0x02,      // the asker's direct children
    OBJECT_SEARCH_ANCESTORS = 0x03,     // the asker and its ancestors
    OBJECT_SEARCH_NEAREST = 0x04,       // the nearest in the tree: those whose common ancestor with the asker is
                                        // lowest (its own subtree, then its parent's, and on up)
    OBJECT_SEARCH_WORLD = 0x05,         // the whole world
    OBJECT_SEARCH_SCOPE_MASK = 0xFF,    // the scope's byte
    OBJECT_SEARCH_UNATTACHED = 0x100,   // take objects out of the live tree too (IsObjectAttached)
    OBJECT_SEARCH_TRUE_COUNT = 0x200    // return the true count, not capped at max
};

// The id that names no object. The others are in level_data_ids.h.
#define OBJECT_ID_NONE -1

ObjectList* GetObjectHashList(World* world, s32 id);
void CollectObjectInSearchScope(PlacedObject* self, s32 scope, s32 takeUnattached, s32 fromGroup, PlacedObject* root,
                                s32 max, s32* count, PlacedObject** found, s32* nearestLevel);
s32 GatherObjectsWithId(World* host, s32 flags, s32 id, BaseObject* rootObject, s32 max, void* foundObjects);
BaseObject* FindFirstObjectById(World* self, s32 flags, s32 id, BaseObject* root);
BaseObject* FindNearestObjectById(World* self, s32 id, BaseObject* root);
BaseObject* FindDescendantById(World* self, s32 id, BaseObject* root);
s32 IsClassOfKind(s32 index, s32 classId);
s32 GatherObjectsOfClass(World* world, s32 flags, s32 classId, BaseObject* rootObject, s32 max, void* foundObjects);
PlacedObject* FindFirstObjectOfClass(World* self, s32 flags, s32 classId, BaseObject* root);
PlacedObject* FindCommonAncestor(PlacedObject* object, PlacedObject* other);

// FindNearestObjectById in self's world, but objects out of the live tree are found too.
inline BaseObject* FindNearestObjectEvenUnattached(BaseObject* self, s32 id)
{
    return FindFirstObjectById(self->world, OBJECT_SEARCH_UNATTACHED | OBJECT_SEARCH_NEAREST, id, self);
}

#endif
