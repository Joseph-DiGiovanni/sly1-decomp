// SPDX-License-Identifier: CC0-1.0
// The functions of chicken_hunt_agent.cpp.
#ifndef CHICKEN_HUNT_AGENT_H
#define CHICKEN_HUNT_AGENT_H

#include "common.h"

struct Chicken;
struct ChickenHuntAgent;
struct HeadingDirection;

void RegisterChickenHuntAgent(ChickenHuntAgent* self);
void UnregisterChickenHuntAgent(ChickenHuntAgent* self);
void CopyChickenHuntAgent(ChickenHuntAgent* self, ChickenHuntAgent* source);
void InitChicken(Chicken* self);
void StartChicken(Chicken* self);
void SetHeadingDirection(f32 heading, HeadingDirection* out);

#endif
