// SPDX-License-Identifier: CC0-1.0
// Hazards: things that hurt Sly and then put him back somewhere safe. A contact hazard (CLASS_CONTACT_HAZARD)
// is a solid part that hurts him when he touches it; a hazard zone (CLASS_HAZARD_ZONE) is a volume that does when
// he is in it, a bottomless pit among them.
#ifndef CONTACT_HAZARD_H
#define CONTACT_HAZARD_H

#include "physics/collider.h"

struct BaseObject;
struct BodyContact;
struct Collider;
struct Player;
struct HitRequest;
struct FadedTransform;
struct Camera;
struct Rat;             // rat.h
struct ContactHazard;

#define HAZARD_RETURN_POINT_CAPACITY 32
#define HAZARD_RAT_CONTACT_CAPACITY 10

// The hit a hazard deals and the places it can put Sly back at afterwards: the points and path curves among the
// owner's children, and other objects he can stand on or hang from that the level data names.
// ReturnPlayerFromHazard picks the best of them.
struct HazardReturnPoints {
    Collider* owner;            // a ContactHazard or a LiquidVolume
    u32 hitKind;                // HitKind
    f32 unusedProperty;         // a property of the level data without effect
    s32 dropsPlayer;            // set, he is put down at the return point; otherwise he is tossed to it
    s32 idCount;
    s32 ids[HAZARD_RETURN_POINT_CAPACITY];
    s32 pointCount;
    BaseObject* points[HAZARD_RETURN_POINT_CAPACITY];
    u8 reserved[8];
};

// A rat touching a contact hazard this frame.
struct RatContact {
    Rat* rat;
    Vec4 point;
    Vec4 normal;
};

struct ContactHazard : Collider {
    HazardReturnPoints returnPoints;
    RatContact ratContacts[HAZARD_RAT_CONTACT_CAPACITY];
    s32 ratContactCount;
};

struct HazardZone : ContactHazard {
};

typedef char check_HazardReturnPoints[sizeof(HazardReturnPoints) == 0x120 ? 1 : -1];
typedef char check_ContactHazard[sizeof(ContactHazard) == 0x860 ? 1 : -1];
typedef char check_HazardZone[sizeof(HazardZone) == 0x860 ? 1 : -1];

void InitContactHazard(ContactHazard* self);
void StartContactHazard(ContactHazard* self);
void UpdateContactHazard(ContactHazard* self, f32 dt);
void CopyContactHazard(ContactHazard* self, ContactHazard* source);
void DrawContactHazardTree(ContactHazard* self, Camera* camera, FadedTransform* transform);
s32 PrepareContactHazardHit(ContactHazard* self, BodyContact* contact, HitRequest* hit);
HazardReturnPoints* GetHazardReturnPoints(ContactHazard* self);
void ClearHazardReturnPoints(ContactHazard* self);
void InitHazardZone(HazardZone* self);
void UpdateHazardZone(HazardZone* self, f32 dt);
void InitHazardReturnPoints(HazardReturnPoints* self, Collider* owner);
void FillHazardReturnPoints(HazardReturnPoints* self);
void ReturnPlayerFromHazard(HazardReturnPoints* self, Player* player);
void PrepareHazardHit(HazardReturnPoints* self, BodyContact* contact, HitRequest* out);
void AddHazardReturnPointId(HazardReturnPoints* self, s32 id);
void AddHazardReturnPoint(HazardReturnPoints* self, BaseObject* object);
void RemoveHazardReturnPoint(HazardReturnPoints* self, BaseObject* object);

#endif
