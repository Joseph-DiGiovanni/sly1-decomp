// SPDX-License-Identifier: CC0-1.0
// TeleportVolume (g_teleportVolumeClass): whatever touches it is put, at rest, at a set place. Its lists
// of objects and classes say what it moves.
#ifndef TELEPORT_VOLUME_H
#define TELEPORT_VOLUME_H

#include "physics/collider.h"
#include "objects/point_object.h"

struct BodyContact;
struct Collider;

struct TeleportVolume : Collider {
    s32 ignoresListed;      // 1: the objects of the lists pass through it; 0: only they are moved
    ObjectIdList objectIds;
    ObjectIdList classIds;
    u8 reserved[4];
    s32 mode;               // a TeleportVolumeMode: which member below holds the place
    union {
        s32 destinationId;  // before its start: the id of destinationPoint, or -1
        PointObject* destinationPoint; // TELEPORT_TO_POINT_OBJECT: the place is this point
        Vec4 destinationPos; // TELEPORT_TO_POSITION: the place
    };
    Collider* pendingTarget; // the object that touched it, moved at the next update
    Collider* placedTarget; // the last one moved: nothing else is until it is twice its radius away
    u8 reservedTail[8];
};

typedef char check_TeleportVolume[sizeof(TeleportVolume) == 0x5B0 ? 1 : -1];

// TeleportVolume::mode: where the volume puts what touches it.
enum TeleportVolumeMode {
    TELEPORT_INACTIVE = 0,
    TELEPORT_TO_POSITION = 1,  // where its only child was at the start
    TELEPORT_TO_POINT_OBJECT = 2, // at the point object destinationId names
};

void InitTeleportVolume(TeleportVolume* self);
void CopyTeleportVolume(TeleportVolume* self, TeleportVolume* src);
void StartTeleportVolume(TeleportVolume* self);
void UpdateTeleportVolume(TeleportVolume* self, f32 dt);
s32 TestTeleportVolumeIgnoresContact(TeleportVolume* self, Collider* other);
void HandleTeleportVolumeContact(TeleportVolume* self, BodyContact* contact, s32 end);
void AddTeleportVolumeObjectId(TeleportVolume* self, s32 id);
void AddTeleportVolumeClassId(TeleportVolume* self, s32 classId);

#endif
