// SPDX-License-Identifier: CC0-1.0
// ActivationGroup: up to eight placed objects of the level that are active or frozen together. The first member that
// decides settles it: one near the camera or forced on makes the group active, one forced off makes it inactive
// (UpdateGroupsNearCamera).
#ifndef ACTIVATION_GROUP_H
#define ACTIVATION_GROUP_H

#include "objects/base_object.h"

struct Collider;
struct World;
struct PlacedObject;

// The objects of an activation group, a liquid volume and its floaters, or the roots an animation player drives,
// as RegisterActivationGroup and UnregisterActivationGroup take them.
struct ObjectSet {
    u8 reserved[8];         // unused
    s32 count;
    union {
        BaseObject** items;
        PlacedObject** objects;
    };
};

#define ACTIVATION_GROUP_ID_CAPACITY 8

struct ActivationGroup : BaseObject {
    s32 idCount;            // the ids of its members
    s32 ids[ACTIVATION_GROUP_ID_CAPACITY];
    ObjectSet members;      // the objects found with those ids
};

typedef char check_ActivationGroup[sizeof(ActivationGroup) == 0x68 ? 1 : -1];

void QueueObjectForRegroup(World* world, PlacedObject* obj);
void MergeObjectClusters(World* world, PlacedObject* self, PlacedObject* other);
void DissolveObjectCluster(World* world, PlacedObject* owner);
void MergeActivationGroup(World* self, ObjectSet* group);
void RegisterActivationGroup(World* world, ObjectSet* group);
void RemoveFromPointerArray(s32* count, void** entries, void* value);
void UnregisterActivationGroup(World* world, ObjectSet* group);
void RegroupQueuedObjects(World* world);
void SetObjectTreeFrozen(PlacedObject* self, s32 frozen);
s32 GetPlacedObjectFrozen(PlacedObject* self, s32* out);
void SetPlacedObjectFrozen(PlacedObject* self, s32 frozen);
void SetColliderFrozen(Collider* self, s32 frozen);
void UpdateGroupsNearCamera(World* world);
void UpdateWorldObjectLists(World* world);
void StartActivationGroup(ActivationGroup* self);
void AddActivationGroupId(ActivationGroup* self, s32 id);

#endif
