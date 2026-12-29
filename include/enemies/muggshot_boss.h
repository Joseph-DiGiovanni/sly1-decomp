// SPDX-License-Identifier: CC0-1.0
// Muggshot, the boss of Sunset Snake Eyes (muggshot_boss.cpp).
#ifndef MUGGSHOT_BOSS_H
#define MUGGSHOT_BOSS_H

#include "enemies/agent.h"
#include "objects/object_link.h"
#include "math/quadratic_curve.h"
#include "effects/ring_params.h"

struct BufferedStream;
struct Camera;
struct Collider;
struct ColliderSpan;
struct DeferredRequest;
struct FadedTransform;
struct ObjectNotice;
struct Vec4;
struct Animation;      // animation.h
struct BlendAnimation; // animation.h
struct ObjectPool;     // object_pool.h
struct RingAnchor;     // ring_params.h
struct StateGraph;     // state_graph.h
struct StateWalker;    // state_walker.h

// Muggshot, the boss of Sunset Snake Eyes. He has three fights, each in its own place (MUGGSHOT_STAGE_KEY_*,
// level_data_ids.h). The mirrors Sly has turned burn him at the end of each: he retreats after the first two
// and is beaten by the third.
#define MUGGSHOT_PHASE_COUNT 3
struct MuggshotBoss : Agent {
    s32 disabled;           // set by the level's script to keep him from Sly
    GaitClip gaitClips[GAIT_CLIP_COUNT]; // his walk and run
    BlendAnimation* gaitBlend; // the clip of his chase, blended from them
    s32 leftFootDown;       // whether the foot stood on the ground in the last frame
    s32 rightFootDown;
    StateGraph* walkerGraph;
    StateWalker* walker;    // the stage of the fight
    BaseObject* returnObject; // where he retreats to, set by the script
    ObjectPool* leftGunPool;
    ObjectPool* rightGunPool;
    s32 ringAnchorCount;
    RingAnchor* ringAnchors; // the parts of him the burn ring goes around
    s32 phase;              // the fights he has lost
    s32 burning;
    Animation* phaseEndClips[MUGGSHOT_PHASE_COUNT]; // he burns with at the end of each fight
    s32 pendingStage;       // the stage he goes to once his hurt state ends, STATE_WALKER_KEY_NONE for none
    Vec4 aimPoint;          // where he fires
};

typedef char check_MuggshotBoss[sizeof(MuggshotBoss) == 0xE50 ? 1 : -1];

void InitMuggshotBoss(MuggshotBoss* self);
void LoadMuggshotBoss(MuggshotBoss* self, BufferedStream* stream);
void StartMuggshotBoss(MuggshotBoss* self);
void DrawMuggshotBossBurnRing(DeferredRequest* request);
void DrawMuggshotBoss(MuggshotBoss* self, Camera* camera, FadedTransform* transform);
Collider* FindFirstColliderOnSweptSegment(s32 flags, Vec4* start, Vec4* end, s32 count, Collider** colliders,
                                          ColliderSpan* hitOut, f32 radius);
s32 IsMuggshotBossBlocker(void* boss, Collider* collider);
s32 IsMuggshotBossLineBlocked(MuggshotBoss* self, Vec4* start, Vec4* end);
s32 CanMuggshotBossAttackTarget(MuggshotBoss* self);
s32 CanMuggshotBossSeeTarget(MuggshotBoss* self);
void EnterMuggshotBossState(MuggshotBoss* self, s32 previousState, Animation* clip);
s32 ChooseMuggshotBossState(MuggshotBoss* self);
void AdvanceMuggshotBossPhase(MuggshotBoss* self);
void UpdateMuggshotBoss(MuggshotBoss* self, f32 dt);
void ShowMuggshotBossGauge(MuggshotBoss* self);
void UpdateMuggshotBossGoal(MuggshotBoss* self, s32 onEntry);
void UpdateMuggshotBossState(MuggshotBoss* self);
void LeaveMuggshotBossState(MuggshotBoss* self, s32 nextState);
void HandleMuggshotBossNotification(MuggshotBoss* self, s32 kind, ObjectNotice* notice);
void GetMuggshotBossAssistFactor(MuggshotBoss* self, f32* factorOut);

extern ObjectLink g_muggshotBossLoadLinks[];
extern ObjectLink g_muggshotBossStartLinks[];
extern s32 g_muggshotBossPhaseEndClipIds[];
extern RingAnchor g_muggshotBossRingAnchors[];
extern s32 g_muggshotBossSeeThroughClasses[];
extern f32 g_muggshotBossLineRadius;
extern f32 g_muggshotBossAimLookaheadTime;
extern f32 g_muggshotBossLeadTimeLimits[];
extern s32 g_muggshotBossPhaseEndStates[];
extern s32 g_muggshotBossRetreatStages[];
extern PaddedQuadratic g_muggshotBossPaceCurve;
extern PaddedQuadratic g_muggshotBossAssistedPaceCurve;
extern PaddedQuadratic g_muggshotBossTurnBlendCurve;
extern f32 g_muggshotBossUnusedTime;
extern f32 g_muggshotBossShotHeight;
extern f32 g_muggshotBossShotRaise;

#endif
