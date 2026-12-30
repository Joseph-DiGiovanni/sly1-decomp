// SPDX-License-Identifier: CC0-1.0
// The solving of the contacts between bodies (Collider, collider.h): the passes of a solve, and how an impulse
// moves a body's parts.
#ifndef CONTACT_SOLVER_H
#define CONTACT_SOLVER_H

#include "common.h"
#include "objects/placed_object.h"

struct ActiveSetItem;   // active_set_solver.h
struct BodyContact;
struct Collider;
struct World;

// The passes of a contact solve (SolveColliderGroups). After the objects' updates UpdateWorld runs
// SOLVE_HALF_STEP, moving the bodies with it, and then SOLVE_DEPTH | SOLVE_VELOCITY on the contacts they
// have there. The item flags tell a clamp-contact-limit method what it is given.
enum ContactSolveFlag {
    SOLVE_HALF_STEP = 0x1,      // the velocities at the middle of the step
    SOLVE_VELOCITY = 0x2,       // the velocities at its end, with bounce
    SOLVE_DEPTH = 0x4,          // the bodies pushed apart
    SOLVE_ITEM_NORMAL = 0x8,    // the item is a contact's along its normal
    SOLVE_ITEM_FRICTION = 0x10, // the item is a contact's friction
};

// How a part's motion changes, for one unit of a solver item or by the solved items together.
struct ImpulseRow {
    Vec4 linear;
    Vec4 angular;
};

void NumberColliderParts(Collider* self, s32* count, Collider** parts);
void ComputeColliderPointVelocity(Collider* part, Vec4* point, ImpulseRow* row, Vec4* out);
void ComputeColliderImpulseResponse(Collider* self, s32 passFlags, BodyContact* contact, s32 endIndex,
                                    ActiveSetItem* item, ImpulseRow* rows);
void AddParentVelocityToChildRows(Collider* self, s32 passFlags, s32 partCount, Collider** parts, ImpulseRow* rows);
void SolveContacts(World* world, s32 bodyCount, Collider** bodies, s32 contactCount, BodyContact** contacts, f32 dt,
                   s32 flags);
s32 CollectGroupContacts(s32 count, Collider** bodies, s32 cap, BodyContact** out);
void CollectConnectedColliders(Collider* self, s32* outGroupCount, Collider** group, s32* outFixedCount,
                               Collider** fixed);
void SetColliderHeldStill(Collider* self, s32 held);
void SortCollidersByContactCount(s32 n, Collider** bodies);
void SolveColliderGroup(World* world, s32 count, Collider** bodies, f32 dt, s32 flags);
void SolveColliderGroups(World* self, s32 flags, f32 dt);

#endif
