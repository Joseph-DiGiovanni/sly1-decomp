// SPDX-License-Identifier: CC0-1.0
// Sir Raleigh, the boss of Tide of Terror (raleigh_boss.cpp).
#ifndef RALEIGH_BOSS_H
#define RALEIGH_BOSS_H

#include "enemies/cone_guard.h"
#include "objects/object_link.h"

struct Animation;
struct Collider;
struct PlacedObject;
struct Vec4;
struct StateGraph;  // state_graph.h
struct StateWalker; // state_walker.h

// Sir Raleigh, the boss of Tide of Terror (a cone guard). Swollen with air he bounces after Sly over a
// ring of platforms; out of bounces he deflates and can be hit. Each of his first three hits brings his next
// phase (RALEIGH_KEY_*, level_data_ids.h), and the fourth defeats him.
#define RALEIGH_HIT_COUNT 4
#define RALEIGH_PLATFORM_COUNT 6
struct RaleighBoss : ConeGuard {
    StateGraph* stateGraph;
    StateWalker* stateWalker; // the phase of the fight, for the level
    s32 phase;
    s32 bouncesLeft;        // before he deflates
    BaseObject* returnObject; // his dais in the middle of the ring
    PlacedObject* platforms[RALEIGH_PLATFORM_COUNT];
    PlacedObject* lastPlatform; // the one he landed on last
    s32 hitFlagIndices[RALEIGH_HIT_COUNT]; // the flag that remembers each hit across a retry
    s32 phasesLeft;         // unused
    u8 reserved[12];
};

typedef char check_RaleighBoss[sizeof(RaleighBoss) == 0xCA0 ? 1 : -1];

void InitRaleighBoss(RaleighBoss* self);
void StartRaleighBoss(RaleighBoss* self);
PlacedObject* FindNearestRaleighPlatform(RaleighBoss* self, Vec4* point);
void EnterRaleighBossState(RaleighBoss* self, s32 previousState, Animation* clip);
s32 ChooseRaleighBossState(RaleighBoss* self);
s32 CanRaleighBossSeeTarget(RaleighBoss* self);
s32 CanRaleighBossAttackTarget(RaleighBoss* self);
void LeapRaleighBossToPathPoint(RaleighBoss* self);
void LandRaleighBossLeap(RaleighBoss* self);
void UpdateRaleighBossGoal(RaleighBoss* self, s32 onEntry);
void UpdateRaleighBossState(RaleighBoss* self);
void ShowRaleighBossGauge(RaleighBoss* self);
s32 TestRaleighBossIgnoresContact(RaleighBoss* self, Collider* other);

extern ObjectLink g_raleighBossLinks[];

#endif
