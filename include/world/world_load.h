// SPDX-License-Identifier: CC0-1.0
// The functions and globals of world_load.cpp.
#ifndef WORLD_LOAD_H
#define WORLD_LOAD_H

#include "common.h"
#include "world/world_load_request.h"

struct DiscFileKey;
struct WorldLoadRequest;

void QueueWorldLoad(WorldLoadRequest* self, const DiscFileKey* key, s32 arrivalPointId, s32 arrivalScopeId, s32 flags);
void RunPendingWorldLoad(WorldLoadRequest* self);
void ReloadLevel(s32 mode);

extern WorldLoadRequest g_worldLoadRequest;

#endif
