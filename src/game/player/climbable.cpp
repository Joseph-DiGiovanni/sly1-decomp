// SPDX-License-Identifier: CC0-1.0
// The climbables (Climbable), the ropes, pipes and poles Sly climbs once his cane has hold of them.
#include "common.h"
#include "objects/path_curve_object.h"
#include "objects/object_finder.h"
#include "objects/base_object.h"
#include "system/linked_list.h"
#include "player/climbable.h"
#include "world/global_tables.h"
#include "math/math_constants.h"
#include "audio/sound_effect_id.h"

ObjectList g_climbableList = { NULL };

void InitClimbableList(void)
{
    SetListLinkOffset(&g_climbableList, offsetof(Climbable, link));
}

void ClearClimbableList(void)
{
    ClearList(&g_climbableList);
}

void InitClimbable(Climbable* self)
{
    InitObject(self);
    self->frontAxis = g_unitXVector;
    self->releaseSound = SOUND_EFFECT_RELEASE;
    self->grabSound = SOUND_EFFECT_GRAB;
    self->climbFlip = CLIMB_FLIP_BY_SLOPE;
    self->maxHeightAbove = F32_MAX;
    self->steerGuideId = OBJECT_ID_NONE;
}

void RegisterClimbable(Climbable* self)
{
    RegisterObject(self);
    AppendToList(&g_climbableList, self);
}

void UnregisterClimbable(Climbable* self)
{
    UnregisterObject(self);
    RemoveFromList(&g_climbableList, self);
}

// Starts the climbable and finds its steering guide, if it has one.
void StartClimbable(Climbable* self)
{
    StartObject(self);
    if (self->steerGuideId != OBJECT_ID_NONE) {
        self->steerGuide = (PathCurveObject*)FindFirstObjectById(self->world, OBJECT_SEARCH_NEAREST, self->steerGuideId, self);
    }
}

// Copies the climbable but keeps its own list link.
void CopyClimbable(Climbable* self, Climbable* src)
{
    PathCurveObjectLink link = self->link;
    CopyObjectData(self, src);
    self->link = link;
}
