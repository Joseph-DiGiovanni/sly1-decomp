// SPDX-License-Identifier: CC0-1.0
// The functions of object_class.cpp.
#ifndef OBJECT_CLASS_H
#define OBJECT_CLASS_H

#include "common.h"

struct BaseObject;

s32 IsObjectOfKind(BaseObject* object, s32 classId);
void EnsureCustomPropertyList(BaseObject* self);
void GetObjectClassId(BaseObject* self, s32* out);

#endif
