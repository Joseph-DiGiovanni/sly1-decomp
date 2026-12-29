// SPDX-License-Identifier: CC0-1.0
// The Panda King, the boss of Fire in the Sky (panda_king_boss.cpp).
#ifndef PANDA_KING_BOSS_H
#define PANDA_KING_BOSS_H

#include "enemies/agent.h"

struct ObjectEvent;
struct Animation; // animation.h

// The Panda King, the boss of Fire in the Sky. The level's script runs his attacks and gives him the hit
// animations with which he only shakes off a blow (HandlePandaKingBossObjectEvent).
struct PandaKingBoss : Agent {
    s32 hitCount;           // the blows he has taken, read and reset by the level's script
    Animation* hitAnimation; // what he plays when hit: by a forehand cane swing or anything but the two below
    Animation* backhandHitAnimation; // by any other cane swing
    Animation* jumpAttackHitAnimation; // by the jump attack
    AnimationPlayer* hitPlayer;
    s32 seesTarget;         // set by the level's script to send him at Sly
    u8 reserved[8];
};

typedef char check_PandaKingBoss[sizeof(PandaKingBoss) == 0xC30 ? 1 : -1];

void StartPandaKingBoss(PandaKingBoss* self);
s32 CanPandaKingBossSeeTarget(PandaKingBoss* self);
void UpdatePandaKingBossGoal(PandaKingBoss* self, s32 onEntry);
void UpdatePandaKingBossState(PandaKingBoss* self);
void EnterPandaKingBossState(PandaKingBoss* self, s32 previousState, Animation* clip);
void UpdatePandaKingBoss(PandaKingBoss* self, f32 dt);
void ShowPandaKingBossGauge(PandaKingBoss* self);
s32 HandlePandaKingBossObjectEvent(PandaKingBoss* self, ObjectEvent* event);
void SetPandaKingBossHitAnimations(PandaKingBoss* self, Animation* hit, Animation* backhand, Animation* jumpAttack);

#endif
