// SPDX-License-Identifier: CC0-1.0
// The class of an object (BaseObject::desc): its id and what it derives from; and the list of an object's
// custom properties.
#include "common.h"
#include "objects/base_object.h"
#include "script/script_interpreter.h"
#include "objects/object_class.h"
#include "script/script_value.h"

// Whether the object is of the class or of one under it.
s32 IsObjectOfKind(BaseObject* object, s32 classId)
{
    return IsClassHeadOfKind(&object->desc->head, classId);
}

// Makes the object's list of custom properties, a root of the script collector, if it has none.
void EnsureCustomPropertyList(BaseObject* self)
{
    if (!self->customProperties) {
        self->customProperties = NewScriptBindingList();
        AddScriptRootBindingList(&g_scriptCollector, self->customProperties);
    }
}

// The id of the object's class.
void GetObjectClassId(BaseObject* self, s32* out)
{
    *out = self->desc->head.id;
}
