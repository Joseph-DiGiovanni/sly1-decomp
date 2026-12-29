// SPDX-License-Identifier: CC0-1.0
// The functions of object_loading.cpp.
#ifndef OBJECT_LOADING_H
#define OBJECT_LOADING_H

#include "common.h"

struct BaseObject;
struct BufferedStream;
struct PlacedObject;
struct PropertyDescriptor;
struct World;

void InitObjectProperties(void);
BaseObject* CreateObject(s32 classIndex, World* world, PlacedObject* parent, s32 id, s32 scriptId);
void ApplyPropertyRecord(void* obj, PropertyDescriptor* desc, BufferedStream* stream);
void ReadPropertyRecords(void* self, BufferedStream* stream);
s32 GetKeyedObjectIndex(s32 id);
void LoadChildObjects(World* self, PlacedObject* parent, BufferedStream* stream);
void ApplyObjectClassDefaults(BaseObject* self);

#endif
