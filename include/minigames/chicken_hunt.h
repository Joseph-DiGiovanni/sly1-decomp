// SPDX-License-Identifier: CC0-1.0
// ChickenHuntManager (g_chickenHuntManagerClass), the manager of Down Home Cooking
// (chicken_hunt.cpp): Sly has 90 seconds to whack 50 chickens, which come out of the spawns around
// him, and from three tenths of them on pairs of bomb roosters come out after him. The chickens and the roosters are
// agents too (ChickenHuntAgent).
#ifndef CHICKEN_HUNT_H
#define CHICKEN_HUNT_H

#include "characters/agent.h"
#include "objects/placed_object.h"
#include "math/progress_blend.h"
#include "math/shapes.h"
#include "math/value_range.h"
#include "objects/object_link.h"

struct HeadingDirection;
struct ObjectEvent;
struct TimerElement;
struct Animation;       // animation.h
struct AnimationPlayer; // pose_source.h
struct ObjectPool;      // object_pool.h
struct StateGraph;      // state_graph.h
struct StateWalker;     // state_machine.h

// The hunt's tuning over its progress, the share of the goal whacked (ComputeChickenHuntRates).
struct ChickenHuntTuning {
    ProgressBlend maxChickens;      // the most chickens out at once
    ProgressRangeBlend chickenDelay; // the wait before the next chicken
    f32 roosterTrigger;             // the progress past which the bomb roosters start coming
    ValueRange roosterDelayFrom;    // the wait before the next pair of roosters, as a ProgressRangeBlend
    ValueRange roosterDelayTo;
    PaddedQuadratic roosterDelayCurve;
    ProgressBlend roosterSpeed;     // the speed a running rooster's clip plays at
    ProgressBlend chickenSpeed;     // and a running chicken's
};

typedef char check_ChickenHuntTuning[sizeof(ChickenHuntTuning) == 0xB0 ? 1 : -1];

// A place the chickens and roosters come out of.
struct ChickenHuntSpawn {
    union {
        s32 id;             // the object's id, until StartChickenHuntManager finds it
        BaseObject* object;
    };
    BaseObject* exitPoint;  // where they come out, and the way they face
    Animation* animation;   // the clip of the object that lets one out
    AnimationPlayer* animationPlayer; // its player while it runs
    s32 taken;              // a chicken or rooster is still coming out
};

#define CHICKEN_HUNT_SPAWN_CAPACITY 16

struct ChickenHuntManager : PlacedObject {
    s32 chickensWhacked;
    s32 chickenGoal;        // 50 by default
    f32 timeLimit;          // 90 seconds by default
    s32 spawnCount;
    ChickenHuntSpawn spawns[CHICKEN_HUNT_SPAWN_CAPACITY];
    ObjectPool* bombRoosterPool;
    ObjectPool* chickenPool;
    StateGraph* stageGraph;
    StateWalker* stageWalker; // the stage of the hunt (CHICKEN_HUNT_STAGE_KEY_PLAYING)
    s32 lastStage;
    ValueRange chickenDelay; // the values of tuning at the hunt's progress
    ValueRange roosterDelay;
    f32 roosterClipSpeed;   // the speeds their running clips play at
    f32 chickenClipSpeed;
    s32 maxChickens;
    s32 maxBombRoosters;    // CHICKEN_HUNT_MAX_BOMB_ROOSTERS
    s32 chickensOut;
    s32 bombRoostersOut;
    f32 nextRoosterTime;    // TIME_NEVER until the roosters start coming, and while the most are out
    f32 nextChickenTime;    // TIME_NEVER while the most are out
    s32 roostersStarted;    // the progress has passed roosterTrigger
    u8 reserved[8];
    PaddedQuadratic assistCurve; // the weight of the tuning at full assist by the level's assist level
    ChickenHuntTuning tunings[2]; // the tuning at no assist and at full assist
    ChickenHuntTuning tuning; // the two blended for the level's assist level
    s32 editedTuning;       // which of tunings the level's tuning properties set (GetChickenHuntTuning)
};

typedef char check_ChickenHuntManager[sizeof(ChickenHuntManager) == 0x6A0 ? 1 : -1];

// The place of an agent of the chicken hunt in World::chickenHuntAgents.
struct ChickenHuntAgent;
struct AgentListLink {
    ChickenHuntAgent* next;
    ChickenHuntAgent* prev;
};

// What the chicken and the bomb rooster of Down Home Cooking share: the world's
// list of them, by which a fleeing chicken keeps clear of the others and a rooster sets off the
// roosters it touches (chicken_hunt.cpp).
struct ChickenHuntAgent : Agent {
    AgentListLink listLink; // the link in World::chickenHuntAgents
    u8 reserved[8];
};

// A chicken of Down Home Cooking: it flees Sly, who has to whack them.
struct Chicken : ChickenHuntAgent {
    s32 targetNear;         // it has noticed Sly (CanChickenSeeTarget)
    s32 countValue;         // what it adds to the hunt's count, 1 at set-up
    ChickenHuntSpawn* spawn; // the spawn it is coming out of
    s32 number;             // picks the frames it chooses its way in (InitChicken)
};

// A bomb rooster of Down Home Cooking: it runs at Sly and blows up on touching him.
struct BombRooster : ChickenHuntAgent {
    ChickenHuntSpawn* spawn; // the spawn it is coming out of
    f32 runSpeed;           // the speed its running clip plays at
    u8 reserved[8];
};

typedef char check_ChickenHuntAgent[sizeof(ChickenHuntAgent) == 0xC20 ? 1 : -1];
typedef char check_Chicken[sizeof(Chicken) == 0xC30 ? 1 : -1];
typedef char check_BombRooster[sizeof(BombRooster) == 0xC30 ? 1 : -1];

void RegisterChickenHuntAgent(ChickenHuntAgent* self);
void UnregisterChickenHuntAgent(ChickenHuntAgent* self);
void CopyChickenHuntAgent(ChickenHuntAgent* self, ChickenHuntAgent* source);
void InitChicken(Chicken* self);
void StartChicken(Chicken* self);
void SetHeadingDirection(f32 heading, HeadingDirection* out);
void UpdateChickenFleeGoal(Chicken* self, s32 onEntry);
s32 CanChickenSeeTarget(Chicken* self);
s32 HandleChickenObjectEvent(Chicken* self, ObjectEvent* event);
void EnterChickenState(Chicken* self, s32 oldState, Animation* clip);
s32 ChooseBombRoosterState(BombRooster* self);
s32 CanBombRoosterSeeTarget(BombRooster* self);
s32 HandleBombRoosterObjectEvent(BombRooster* self, ObjectEvent* event);
void EnterBombRoosterState(BombRooster* self, s32 oldState, Animation* clip);
void InitChickenHuntManager(ChickenHuntManager* self);
void StartChickenHuntManager(ChickenHuntManager* self);
void ComputeChickenHuntRates(ChickenHuntManager* self);
void RaiseAssistForChickenHuntFailure(ChickenHuntManager* self);
void EndChickenHuntOnTimeout(TimerElement* timer, s32 event);
void UpdateChickenHuntManager(ChickenHuntManager* self, f32 dt);
void ShowChickenHuntDisplays(ChickenHuntManager* self);
ChickenHuntTuning* GetChickenHuntTuning(ChickenHuntManager* self);
void AddChickenHuntSpawn(ChickenHuntManager* self, s32 id);
void ReleaseBombRoosterPair(ChickenHuntManager* self);
void ReleaseChickenAtRandomSpawn(ChickenHuntManager* self);
void RemoveBombRooster(ChickenHuntManager* self, BombRooster* rooster);
void CountWhackedChicken(ChickenHuntManager* self, Chicken* chicken);
void HandleChickenHuntManagerNotification(ChickenHuntManager* self, s32 kind, void* arg);

extern s32 g_chickenGoalPeriod;
extern f32 g_chickenNearRadius;
extern f32 g_chickenFarRadius;
extern ObjectLink g_chickenHuntManagerLinks[];

#endif
