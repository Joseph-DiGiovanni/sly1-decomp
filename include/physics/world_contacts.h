// SPDX-License-Identifier: CC0-1.0
// The functions of world_contacts.cpp.
#ifndef WORLD_CONTACTS_H
#define WORLD_CONTACTS_H

#include "common.h"

struct BodyContact;
struct BodyContactTable;
struct Collider;
struct ContactRow;
struct World;

void SetContactPairFlags(World* self, BodyContactTable* a, BodyContactTable* b, u8 set, u8 clear);
ContactRow* PushContactRow(World* self, BodyContactTable* table, BodyContactTable* other);
ContactRow* UnlinkContactRow(World* unused, ContactRow** head, BodyContactTable* other);
ContactRow* FindContactRow(Collider* self, Collider* other);
BodyContact* GetContactsBetween(Collider* self, Collider* other);
void AddColliderToSweepAxes(World* self, Collider* body);
void RemoveColliderFromSweepAxes(World* self, Collider* body);
void MarkSweepAxesUnsorted(World* self);
void SortSweepAxes(World* self);
void InvalidateContactState(World* unused, Collider* collider, u32 bits);
void UpdateWorldContacts(World* self, s32 sweep);
void InitContactPairFlags(World* self, Collider* body);

#endif
