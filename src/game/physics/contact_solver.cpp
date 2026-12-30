// SPDX-License-Identifier: CC0-1.0
// The solving of the contacts between bodies: what an impulse does to a body's parts, the groups of bodies that
// touch each other, and the passes that push them apart and change their velocities.
#include "common.h"
#include "objects/class_id.h"
#include "system/game_clock.h"
#include "system/list_iter.h"
#include "physics/collider.h"
#include "world/world.h"
#include "objects/base_object.h"
#include "vu0.h"
#include "math/normalize.h"
#include "physics/active_set_solver.h"
#include "system/list_walk.h"
#include "physics/collider_contact.h"
#include "objects/placed_object.h"
#include "math/math_helpers.h"
#include "system/heap.h"
#include "system/block_copy.h"
#include "world/global_tables.h"
#include "sdk/memory_set.h"
#include "kernel_calls.h"
#include "libm.h"
#include "system/scope_marker.h"
#include "math/vector_tests.h"
#include "physics/contact_solver.h"

// Collider's number-parts method: lists the collider and its descendants in parts, each at its number
// (Collider::partIndex), a parent before its children.
void NumberColliderParts(Collider* self, s32* count, Collider** parts)
{
    self->partIndex = *count;
    parts[*count] = self;
    (*count)++;
    SimpleListWalk<BaseObject> walk;
    for (BaseObject* child = walk.First(&self->children); child; child = walk.Next(child->next)) {
        if (child->desc->flags & CLASS_FLAG_COLLIDER) {
            ((Collider*)child)->descriptor()->numberParts((Collider*)child, count, parts);
        }
    }
}

// The velocity at a point in the world of a part that moves by row.
void ComputeColliderPointVelocity(Collider* part, Vec4* point, ImpulseRow* row, Vec4* out)
{
    u128 offset = Vu0::Sub(Vu0::Q(*point), Vu0::Q(part->worldPos));
    Vu0::Q(*out) = Vu0::Add(Vu0::Q(row->linear), Vu0::Cross(Vu0::Q(row->angular), offset));
}

// Collider's impulse-response method: how a unit impulse of a solver item at one end of a contact changes
// the velocity and spin of the part there and of each of its ancestors (rows by part number), before
// what they pass on to their children. With r the point's offset from the part, linear = push / mass and
// angular = inertia^-1 (r x push), as far as the part's anchors let it move; what the linear anchor
// holds back pushes the parent.
void ComputeColliderImpulseResponse(Collider* self, s32 passFlags, BodyContact* contact, s32 endIndex,
                                    ActiveSetItem* item, ImpulseRow* rows)
{
    Vec4 push;
    ContactEnd* end = &contact->end[endIndex];
    // The two ends take equal and opposite impulses.
    if (endIndex == 0) {
        push = item->axis;
    } else {
        Vu0::Q(push) = Vu0::Negate(Vu0::Q(item->axis));
    }
    for (Collider* part = contact->end[endIndex].part; part; part = (Collider*)part->parent) {
        if (part->anchorsLocked) {
            if (part->lockedToBody) {
                break;
            }
            continue;
        }
        ImpulseRow* row = &rows[part->partIndex];
        Vec4 linear;
        Vec4 torque;
        Vu0::Set(torque, Vu0::Cross(Vu0::Sub(Vu0::Q(end->point), Vu0::Q(part->worldPos)), Vu0::Q(push)));
        ConstrainColliderWorldVector(part, &part->linearAnchor, &push, &linear, &push);
        Vu0::Q(row->linear) = Vu0::MulX(Vu0::Q(linear), Vu0::Scalar(1.0f / part->mass));
        ApplyColliderInverseInertia(part, &torque, &row->angular);
        ConstrainColliderWorldVector(part, &part->angularAnchor, &row->angular, &row->angular, NULL);
    }
}

// Adds a motion to a part's row.
static inline void AddToImpulseRow(ImpulseRow* row, const Vec4& linear, const Vec4& angular)
{
    Vu0::V(row->linear) = Vu0::Add(Vu0::Vec::Of(row->linear), Vu0::Vec::Of(linear));
    Vu0::V(row->angular) = Vu0::Add(Vu0::Vec::Of(row->angular), Vu0::Vec::Of(angular));
}

// Collider's child-rows method: adds to each part's row the motion its parent's row gives it: the parent's
// velocity at the part's position and its spin, as far as the part's anchors do not let it move freely.
// A part that turns freely about a point off its center (offset) also swings.
void AddParentVelocityToChildRows(Collider* self, s32 passFlags, s32 partCount, Collider** parts, ImpulseRow* rows)
{
    Vec4 vel;
    Vec4 spin;
    Vec4 localVel;
    Vec4 axis;
    Vec4 inertiaAxis;
    Vec4 worldOffset;
    Vec4 swing;
    // Parents come before their children, the body first
    for (s32 i = 1; i < partCount; i++) {
        Collider* part = parts[i];
        Collider* parent = (Collider*)part->parent;
        ImpulseRow* row = &rows[part->partIndex];
        ImpulseRow* parentRow = &rows[parent->partIndex];
        ComputeColliderPointVelocity(parent, &part->worldPos, parentRow, &vel);
        if (part->anchorsLocked) {
            AddToImpulseRow(row, vel, parentRow->angular);
            continue;
        }
        ConstrainColliderWorldVector(part, &part->linearAnchor, &vel, NULL, &vel);
        ConstrainColliderWorldVector(part, &part->angularAnchor, &parentRow->angular, NULL, &spin);
        if (part->angularAnchor.mode != ANCHOR_LOCKED && !IsVectorNegligible(Vu0::V(part->offset).q, 0.0001f)) {
            // The axis the velocity turns the offset about, in the part's frame...
            Vu0::V(localVel) = Vu0::RotateTransposed(part->worldRot, Vu0::Vec::Of(vel));
            Vu0::V(axis) = Vu0::Cross(Vu0::Vec::Of(part->offset), Vu0::Vec::Of(localVel));
            // ...and the spin about it: (v x r) / |r|^2, scaled by m / (m + I_axis / |offset|^2).
            if (NormalizeVector(axis, g_zeroVector) > 0.0001f) {
                Vu0::V(inertiaAxis) = Vu0::RotateXyz(part->inertia, Vu0::Vec::Of(axis));
                f32 axisInertia = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Vec::Of(inertiaAxis), Vu0::Vec::Of(axis)));
                f32 offsetSq = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Vec::Of(part->offset), Vu0::Vec::Of(part->offset)));
                f32 mass = part->mass;
                Vu0::V(worldOffset) = Vu0::Rotate(part->worldRot, Vu0::Vec::Of(part->offset));
                f32 worldOffsetSq = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Vec::Of(worldOffset), Vu0::Vec::Of(worldOffset)));
                Vu0::V(swing) = Vu0::Cross(Vu0::Vec::Of(vel), Vu0::Vec::Of(worldOffset));
                Vu0::V(swing) = Vu0::MulX(Vu0::Vec::Of(swing),
                                          Vu0::Vec::Scalar(mass / (mass + axisInertia / offsetSq) / worldOffsetSq));
                ConstrainColliderWorldVector(part, &part->angularAnchor, &swing, &swing, NULL);
                Vu0::V(spin) = Vu0::Add(Vu0::Vec::Of(spin), Vu0::Vec::Of(swing));
            }
        }
        AddToImpulseRow(row, vel, spin);
    }
}

// Lets the handler of each end of a contact limit its solver item (clampContactLimit).
static inline void LimitContactItemByHandlers(BodyContact* contact, ActiveSetItem* item, s32 passFlags, f32 dt)
{
    for (s32 end = 0; end < 2; end++) {
        Collider* handler = FindContactHandler(contact->end[end].part, offsetof(ColliderDescriptor, clampContactLimit));
        if (handler) {
            CallClampContactLimit(handler, passFlags, item, end, dt);
        }
    }
}

// How fast a contact's ends part along its normal, negative while they close.
static inline u128 GetContactSpeedAlongNormal(BodyContact* contact)
{
    return Vu0::Dot(Vu0::Q(contact->relativeVelocity), Vu0::Q(contact->normal));
}

// A solve needs no depth pass while no two-sided contact is off by more than MAX_TWO_SIDED_DEPTH and no other one
// pressed in by more than MAX_CONTACT_PENETRATION. It needs no velocity pass while no contact closes, and no
// two-sided one parts, faster than MAX_CONTACT_SPEED.
#define MAX_TWO_SIDED_DEPTH 0.1f
#define MAX_CONTACT_SPEED 5.0f

// How deep the depth pass leaves a one-sided contact pressed in.
#define DEPTH_PASS_REST_PENETRATION 1.0f

// The most parts a body may have.
#define MAX_BODY_PARTS 48

// The most each pass of a solve does to a part: a move and a turn in the depth pass, a change of the velocity and
// of the spin in the others.
#define DEPTH_PASS_MAX_LINEAR 100.0f
#define DEPTH_PASS_MAX_ANGULAR 1.0f
#define HALF_STEP_PASS_MAX_LINEAR 5000.0f
#define HALF_STEP_PASS_MAX_ANGULAR 50.0f
#define VELOCITY_PASS_MAX_LINEAR 5000.0f
#define VELOCITY_PASS_MAX_ANGULAR 50.0f

// Numbers the bodies of a solve, and lists and numbers the parts of each.
static inline void BeginBodySolve(s32 bodyCount, Collider** bodies, s32* partCounts, Collider*** parts)
{
    for (s32 k = 0; k < bodyCount; k++) {
        Collider* body = bodies[k];
        body->solverIndex = k;
        parts[k] = (Collider**)AllocateBackMemory(MAX_BODY_PARTS * sizeof(Collider*));
        body->descriptor()->numberParts(body, &partCounts[k], parts[k]);
    }
}

// Sets up a contact's solver item, along its normal.
static inline void SetNormalItem(BodyContact* contact, ActiveSetItem* item)
{
    item->contact = contact;
    item->axis = contact->normal;
    switch (contact->kind) {
    case CONTACT_KIND_TWO_SIDED:
        item->kind = ACTIVE_SET_KIND_EQUALITY;
        break;
    case CONTACT_KIND_BOUNDED:
        item->kind = ACTIVE_SET_KIND_CONTACT;
        item->bounded = 1;
        item->limit = contact->limit;
        break;
    default:
        item->kind = ACTIVE_SET_KIND_CONTACT;
        break;
    }
}

// What the depth pass is to do to a contact: a one-sided one may stay pressed in a little, a two-sided one ends at 0.
static inline void SetDepthResidual(BodyContact* contact, ActiveSetItem* item)
{
    if (item->kind == ACTIVE_SET_KIND_EQUALITY) {
        item->residual = contact->depth;
    } else {
        item->residual = contact->depth + DEPTH_PASS_REST_PENETRATION;
    }
}

// Stores the speed a contact closes at, and what the velocity pass is to do about it: closing at speed v, it leaves at
// -e v, where e is its bounce give or take 10%.
static inline void SetVelocityResidual(BodyContact* contact, ActiveSetItem* item)
{
    Vu0::StoreX(contact->closingSpeed, GetContactSpeedAlongNormal(contact));
    item->residual = contact->closingSpeed * (contact->bounce * RandomFloatInRange(0.9f, 1.1f) + 1.0f);
}

// Gives each body of a solve its change of velocity, if there was a pass for it, and takes the numbers off again.
static inline void EndBodySolve(s32 bodyCount, Collider** bodies, s32* partCounts, Collider*** parts, s32 flags)
{
    for (s32 i = 0; i < bodyCount; i++) {
        Collider* body = bodies[i];
        body->solverIndex = -1;
        if (flags & SOLVE_HALF_STEP) {
            body->descriptor()->applyPendingImpulseHalfStep(body, 0);
        } else if (flags & SOLVE_VELOCITY) {
            body->descriptor()->applyPendingImpulse(body, 0);
        }
        for (s32 j = 0; j < partCounts[i]; j++) {
            parts[i][j]->partIndex = -1;
        }
    }
}

// Solves the contacts between a set of bodies with the active-set solver, in the passes flags asks for
// (ContactSolveFlag) and the contacts need: SOLVE_DEPTH pushes the bodies apart and moves them at once,
// SOLVE_HALF_STEP and SOLVE_VELOCITY change their velocities, with friction.
void SolveContacts(World* world, s32 bodyCount, Collider** bodies, s32 contactCount, BodyContact** contacts, f32 dt, s32 flags)
{
    ActiveSetSolver solver;
    s32 i;
    // Leave out the depth pass unless a contact is too deep, and the velocity pass unless one's ends move too fast
    if (flags & SOLVE_HALF_STEP) {
        if (contactCount == 0) {
            return;
        }
    } else {
        if (flags & SOLVE_DEPTH) {
            for (i = 0; i < contactCount; i++) {
                BodyContact* contact = contacts[i];
                if (contact->kind == CONTACT_KIND_TWO_SIDED ? fabsf(contact->depth) > MAX_TWO_SIDED_DEPTH
                                                            : contact->depth < -MAX_CONTACT_PENETRATION) {
                    break;
                }
            }
            if (i >= contactCount) {
                flags &= ~SOLVE_DEPTH;
            }
        }
        if (flags & SOLVE_VELOCITY) {
            for (i = 0; i < contactCount; i++) {
                BodyContact* contact = contacts[i];
                if (contact->kind == CONTACT_KIND_TWO_SIDED
                        ? fabsf(Vu0::ToFloat(GetContactSpeedAlongNormal(contact))) > MAX_CONTACT_SPEED
                        : Vu0::ToFloat(GetContactSpeedAlongNormal(contact)) < -MAX_CONTACT_SPEED) {
                    break;
                }
            }
            if (i >= contactCount) {
                flags &= ~SOLVE_VELOCITY;
            }
        }
        if (flags == 0) {
            return;
        }
    }
    // Number the bodies, their parts and the contacts, and make a solver item for each contact
    PushBackMemoryMark();
    Collider*** parts = (Collider***)AllocateBackMemory(bodyCount * sizeof(Collider**));
    s32* partCounts = (s32*)AllocateBackMemory(bodyCount * sizeof(s32));
    FillMemory(partCounts, 0, bodyCount * sizeof(s32));
    BeginBodySolve(bodyCount, bodies, partCounts, parts);
    for (i = 0; i < contactCount; i++) {
        contacts[i]->groupIndex = i;
    }
    InitActiveSetSolver(&solver, contactCount);
    for (i = 0; i < contactCount; i++) {
        BodyContact* contact = contacts[i];
        ActiveSetItem* item = GetSolverItem(&solver, i);
        SetNormalItem(contact, item);
        AddActiveSetItem(&solver, item);
    }
    // Depth pass: the items' x are displacements
    if (flags & SOLVE_DEPTH) {
        for (s32 j = 0; j < contactCount; j++) {
            ActiveSetItem* item = GetSolverItem(&solver, j);
            BodyContact* contact = contacts[j];
            SetDepthResidual(contact, item);
            LimitContactItemByHandlers(contact, item, SOLVE_DEPTH | SOLVE_ITEM_NORMAL, dt);
        }
        RunActiveSetSolver(&solver, SOLVE_DEPTH, contactCount, contacts, partCounts, parts);
        ApplySolvedImpulsesToParts(&solver, bodyCount, partCounts, parts, DEPTH_PASS_MAX_LINEAR, DEPTH_PASS_MAX_ANGULAR);
        for (s32 j = 0; j < bodyCount; j++) {
            bodies[j]->descriptor()->applyPendingMove(bodies[j], 0);
        }
        if (flags == SOLVE_DEPTH) {
            goto done;      // no velocity pass is needed
        }
        ResetActiveSetSolver(&solver);
    }
    if (flags & SOLVE_HALF_STEP) {
        // Half-step pass: no contact goes on closing, and none bounces
        RefreshContactEndPoints(world, contactCount, contacts);
        ComputeContactVelocities(world, contactCount, contacts);
        for (s32 j = 0; j < contactCount; j++) {
            ActiveSetItem* item = GetSolverItem(&solver, j);
            BodyContact* contact = contacts[j];
            Vu0::StoreX(item->residual, GetContactSpeedAlongNormal(contact));
            LimitContactItemByHandlers(contact, item, SOLVE_HALF_STEP | SOLVE_ITEM_NORMAL, dt);
        }
    } else {
        // Velocity pass: contacts bounce
        for (s32 j = 0; j < contactCount; j++) {
            BodyContact* contact = contacts[j];
            ActiveSetItem* item = GetSolverItem(&solver, j);
            SetVelocityResidual(contact, item);
            LimitContactItemByHandlers(contact, item, SOLVE_VELOCITY | SOLVE_ITEM_NORMAL, dt);
        }
    }
    AddFrictionItemsAndSolve(&solver, flags & ~SOLVE_DEPTH, contactCount, contacts, partCounts, parts, dt);
    if (flags & SOLVE_HALF_STEP) {
        ApplySolvedImpulsesToParts(&solver, bodyCount, partCounts, parts, HALF_STEP_PASS_MAX_LINEAR, HALF_STEP_PASS_MAX_ANGULAR);
    } else {
        ApplySolvedImpulsesToParts(&solver, bodyCount, partCounts, parts, VELOCITY_PASS_MAX_LINEAR, VELOCITY_PASS_MAX_ANGULAR);
    }
done:
    EndBodySolve(bodyCount, bodies, partCounts, parts, flags);
    if (flags & SOLVE_HALF_STEP) {
        for (i = 0; i < contactCount; i++) {
            contacts[i]->push = solver.items[i].x;
        }
    } else if (flags & SOLVE_VELOCITY) {
        for (i = 0; i < contactCount; i++) {
            contacts[i]->impulse = solver.items[i].x;
        }
    }
    PopBackMemoryMark();
}

// Gathers the contacts of a group of bodies, each once, up to cap of them. Returns their number. Contacts
// with a body whose contactsTaken is set before the call are left out.
s32 CollectGroupContacts(s32 count, Collider** bodies, s32 cap, BodyContact** out)
{
    s32 contactCount = 0;
    s32 i;
    Collider* body;
    for (i = 0; i < count; i++) {
        body = bodies[i];
        body->contactsTaken = 1;
        for (BodyContact* contact = body->extraContacts; contact; contact = contact->next) {
            if (contactCount >= cap) {
                goto full;
            }
            out[contactCount++] = contact;
        }
        for (ContactRow* row = body->contacts->head; row; row = row->next) {
            if (row->other->contactsTaken) {
                continue;
            }
            for (BodyContact* contact = row->head; contact; contact = contact->next) {
                if (contactCount >= cap) {
                    goto full;
                }
                out[contactCount++] = contact;
            }
        }
    }
full:
    for (i = 0; i < count; i++) {
        body = bodies[i];
        body->contactsTaken = 0;
    }
    return contactCount;
}

// Finds the bodies connected to one through contacts, breadth first: the group that moves together, and
// the fixed bodies it touches, which do not connect it further. The group's bodies stay marked
// (groupVisited) so that no other group takes them.
void CollectConnectedColliders(Collider* self, s32* outGroupCount, Collider** group, s32* outFixedCount, Collider** fixed)
{
    s32 groupCount = 1;
    s32 fixedCount = 0;
    group[0] = self;
    self->groupVisited = 1;
    s32 i;
    for (i = 0; i < groupCount; i++) {
        for (ContactRow* row = group[i]->contacts->head; row; row = row->next) {
            Collider* other = row->other;
            if (!other->groupVisited && row->head) {
                if (other->treeLocked) {
                    fixed[fixedCount++] = other;
                } else {
                    group[groupCount++] = other;
                }
                other->groupVisited = 1;
            }
        }
    }
    // Other groups may touch the same fixed bodies
    for (i = 0; i < fixedCount; i++) {
        fixed[i]->groupVisited = 0;
    }
    *outGroupCount = groupCount;
    *outFixedCount = fixedCount;
}

// Holds the collider still for a solve, as if both its anchors were locked, or puts its own anchors back.
void SetColliderHeldStill(Collider* self, s32 held)
{
    if (held) {
        self->savedLinearAnchorMode = self->linearAnchor.mode;
        self->savedAngularAnchorMode = self->angularAnchor.mode;
        self->savedAnchorsLocked = self->anchorsLocked;
        self->savedTreeLocked = self->treeLocked;
        self->linearAnchor.mode = ANCHOR_LOCKED;
        self->angularAnchor.mode = ANCHOR_LOCKED;
        self->anchorsLocked = 1;
        self->treeLocked = 1;
    } else {
        self->linearAnchor.mode = self->savedLinearAnchorMode;
        self->angularAnchor.mode = self->savedAngularAnchorMode;
        self->anchorsLocked = self->savedAnchorsLocked;
        self->treeLocked = self->savedTreeLocked;
    }
}

// The most contacting bodies SortCollidersByContactCount counts for a body.
#define SORT_CONTACT_COUNT_CAP 4

// Sorts bodies, stably, by how many others they touch, those with SORT_CONTACT_COUNT_CAP or more last.
// Bug: only a fixed body's are counted, and a group has no fixed body, so the order never changes.
void SortCollidersByContactCount(s32 n, Collider** bodies)
{
    s32 starts[SORT_CONTACT_COUNT_CAP + 1];
    s32 i;

    if (n < 2) {
        return;
    }
    PushBackMemoryMark();
    Collider** sorted = (Collider**)AllocateBackMemory(n * sizeof(Collider*));
    s32* counts = (s32*)AllocateBackMemory(n * sizeof(s32));
    FillMemory(counts, 0, n * sizeof(s32));
    FillMemory(starts, 0, sizeof(starts));
    // starts[c + 1] counts the bodies of count c...
    for (i = 0; i < n; i++) {
        Collider* body = bodies[i];
        u32 count = 0;
        for (ContactRow* row = body->contacts->head; row; row = row->next) {
            if (row->head && body->treeLocked) {
                count++;
                if (count >= SORT_CONTACT_COUNT_CAP) {
                    break;
                }
            }
        }
        counts[i] = count;
        if (count < SORT_CONTACT_COUNT_CAP) {
            starts[count + 1]++;
        }
    }
    // ...and summed, starts[c] is where those of count c begin
    for (i = 1; i < ARRAY_COUNT(starts); i++) {
        starts[i] += starts[i - 1];
    }
    for (i = 0; i < n; i++) {
        sorted[starts[counts[i]]++] = bodies[i];
    }
    CopyMemory(bodies, sorted, n * sizeof(Collider*));
    PopBackMemoryMark();
}

// The most contacts solved at once; a group with as many is split.
#define MAX_GROUP_CONTACTS 64

// Holds every part of a body still for a solve, or lets them go.
static inline void SetBodyHeldStill(Collider* body, s32 held)
{
    ListWalk walk(&body->parts);
    for (Collider* part = NextInList<Collider>(&walk); part; part = NextInList<Collider>(&walk)) {
        SetColliderHeldStill(part, held);
    }
}

// Solves the contacts of one connected group of bodies. A group with too many contacts is split in halves:
// the second half is solved first, without its contacts with the first, then the first against the
// second held still.
void SolveColliderGroup(World* world, s32 count, Collider** bodies, f32 dt, s32 flags)
{
    BodyContact* contacts[MAX_GROUP_CONTACTS];
    s32 contactCount = CollectGroupContacts(count, bodies, MAX_GROUP_CONTACTS, contacts);
    if (contactCount < MAX_GROUP_CONTACTS || count < 2) {
        SolveContacts(world, count, bodies, contactCount, contacts, dt, flags);
        return;
    }
    SortCollidersByContactCount(count, bodies);
    s32 half = count / 2;
    s32 i;
    for (i = 0; i < half; i++) {
        bodies[i]->contactsTaken = 1;
    }
    SolveColliderGroup(world, count - half, bodies + half, dt, flags);
    for (i = 0; i < half; i++) {
        bodies[i]->contactsTaken = 0;
    }
    for (i = half; i < count; i++) {
        SetBodyHeldStill(bodies[i], 1);
    }
    SolveColliderGroup(world, half, bodies, dt, flags);
    for (i = half; i < count; i++) {
        SetBodyHeldStill(bodies[i], 0);
    }
}

// Solves the contacts of the world's bodies, one group of connected bodies at a time, in the passes flags
// asks for (ContactSolveFlag). The half-step pass moves the objects first; it leaves a group out only when all
// its bodies and the fixed ones it touches have settled.
void SolveColliderGroups(World* self, s32 flags, f32 dt)
{
    ListFrame it;
    ScopeMarker scope;
    s32 i;
    Collider* body;
    PushBackMemoryMark();
    Collider** group = (Collider**)AllocateBackMemory(self->bodyCount * sizeof(Collider*));
    s32 groupCount = 0;
    Collider** fixed = (Collider**)AllocateBackMemory(self->bodyCount * sizeof(Collider*));
    s32 fixedCount = 0;
    // The solver works in cached memory alone and has no need of this
    SyncCache(CACHE_WRITE_BACK_DATA);
    if (flags & SOLVE_HALF_STEP) {
        // The roots no group moves: those that are not colliders, and the fixed bodies
        BeginListWalk(&it, &self->activeRoots);
        while (PlacedObject* root = NextInList<PlacedObject>(&it)) {
            if ((!(root->desc->flags & CLASS_FLAG_COLLIDER) || ((Collider*)root)->treeLocked)
                && root->restFrames < REST_FRAMES_SETTLED) {
                root->descriptor()->move(root, g_gameClock.dt, 0);
            }
        }
        EndListWalk(&it);
    }
    for (body = (Collider*)self->updatedObjects.head; body; body = (Collider*)body->updatedLink.next) {
        if (body->groupVisited) {
            continue;
        }
        if (body->treeLocked) {
            continue;
        }
        CollectConnectedColliders(body, &groupCount, group, &fixedCount, fixed);
        if (flags & SOLVE_HALF_STEP) {
            for (i = 0; i < groupCount; i++) {
                if (group[i]->restFrames < REST_FRAMES_SETTLED) {
                    break;
                }
            }
            if (i >= groupCount) {
                s32 j;
                for (j = 0; j < fixedCount; j++) {
                    if (fixed[j]->restFrames < REST_FRAMES_SETTLED) {
                        break;
                    }
                }
                if (j >= fixedCount) {
                    continue;
                }
            }
            for (i = 0; i < groupCount; i++) {
                group[i]->descriptor()->move(group[i], g_gameClock.dt, 0);
            }
        }
        SolveColliderGroup(self, groupCount, group, dt, flags);
        for (i = 0; i < groupCount; i++) {
            if (!IsObjectTreeAtRest(group[i])) {
                ResetRootRestFrames(group[i]);
            }
        }
    }
    for (body = (Collider*)self->bodies.head; body; body = (Collider*)body->bodyLink.next) {
        body->groupVisited = 0;
    }
    PopBackMemoryMark();
}
