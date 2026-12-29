// SPDX-License-Identifier: CC0-1.0
// The power-ups: the moves from the pages of the Thievius Raccoonus that Sly selects with L2 and R2 and
// uses with Triangle.
#ifndef POWER_UP_H
#define POWER_UP_H

#include "objects/object_link.h"
#include "math/ramp_profile.h"

struct Decoy;
struct ObjectEvent;
struct ObjectNotice;
struct PadRecord;
struct PlacedObject;
struct Player;

enum PowerUp {
    POWER_UP_NONE = -1,
    POWER_UP_DIVE = 0,
    POWER_UP_ROLL = 1,
    POWER_UP_SLOW = 2,      // slow motion
    POWER_UP_MINE = 3,      // the explosive hat
    POWER_UP_FAST = 4,      // the game runs faster while Triangle is held
    POWER_UP_DECOY = 5,
    POWER_UP_STUN = 6,      // every guard stands still
    POWER_UP_COUNT = 7,
};

void SelectPowerUp(s32 powerUp);
void UpdatePowerUps(Player* self, PadRecord* pad);
s32 FindNextUsablePowerUp(PadRecord* pad, s32 start, s32 count, s32* rewards);
void SetStunActive(Player* self, s32 active);
void StartDecoy(Decoy* self);
void TakeDecoyHit(Decoy* self, PlacedObject* hitter, s32 forced);
void UpdateDecoy(Decoy* self, f32 dt);
void StepDecoy(Decoy* self, f32 dt);
void CollectDecoyContacts(Decoy* self);
s32 HandleDecoyObjectEvent(Decoy* self, ObjectEvent* ev);
void ComputeDecoyWorldFrame(Decoy* self);
void HandleDecoyNotification(Decoy* self, s32 kind, ObjectNotice* notice);

extern s32 g_powerUpRewards[];
#ifdef VERSION_EU
extern s32 g_powerUpLabels[];
#else
extern const char* g_powerUpLabels[];
#endif
extern s32 g_selectedPowerUp;
extern RampProfileHead g_fastTimeRamp;
extern f32 g_fastTimeScale;
extern f32 g_slowTimeScale[];
extern ObjectLink g_decoyLinks[];

#endif
