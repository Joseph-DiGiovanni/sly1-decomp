// SPDX-License-Identifier: CC0-1.0
// The spire points (SpirePoint), the points Sly can land and perch on, in the world's list of them.
#include "common.h"
#include "world/world.h"
#include "objects/point_object.h"
#include "objects/base_object.h"
#include "system/object_list.h"
#include "player/spire_point.h"
#include "math/math_constants.h"

// Sets up a spire point, which Sly can leap to from any height.
void InitSpirePoint(SpirePoint* self)
{
    InitObject(self);
    self->maxHeightAbove = F32_MAX;
}

void RegisterSpirePoint(SpirePoint* self)
{
    RegisterObject(self);
    AppendToList(&self->world->spirePoints, self);
}

void UnregisterSpirePoint(SpirePoint* self)
{
    UnregisterObject(self);
    RemoveFromList(&self->world->spirePoints, self);
}

// Copies the spire point but keeps its own list link.
void CopySpirePoint(SpirePoint* self, SpirePoint* src)
{
    PointObjectLink saved = self->link;
    CopyObjectData(self, src);
    self->link = saved;
}
