// SPDX-License-Identifier: CC0-1.0
// Bentley's signal repeaters, the checkpoints of the levels (signal_repeater.cpp). Sly activates one by
// passing it, when it snaps his picture, or by hitting it; after a lost life he comes back there.
#ifndef SIGNAL_REPEATER_H
#define SIGNAL_REPEATER_H

#include "physics/collider.h"
#include "objects/flag_table.h"
#include "objects/object_link.h"

struct BufferedStream;
struct FlagTable;
struct ObjectEvent;
struct Vec4;
struct Animation;       // animation.h
struct ZoneShape;       // transform_object.h
struct StateGraph;      // state_graph.h
struct StateWalker;     // state_walker.h

#define SIGNAL_REPEATER_ANIMATION_CAPACITY 4
#define SIGNAL_REPEATER_TRIGGER_CAPACITY 4

struct SignalRepeater : Collider {
    s32 animationIdCount;
    s32 animationIds[SIGNAL_REPEATER_ANIMATION_CAPACITY]; // the animations the level names by id
    s32 animationCount;
    Animation* animations[SIGNAL_REPEATER_ANIMATION_CAPACITY]; // played as it activates
    s32 triggerIdCount;
    s32 triggerIds[SIGNAL_REPEATER_TRIGGER_CAPACITY]; // the trigger shapes the level names by id
    s32 triggerCount;
    ZoneShape* triggers[SIGNAL_REPEATER_TRIGGER_CAPACITY]; // the shapes Sly activates it by entering
    s32 arrivalId;          // the id of arrivalPoint, or OBJECT_ID_NONE for the one among its children
    BaseObject* arrivalPoint; // where Sly comes back
    StateGraph* stateGraph;
    StateWalker* walker;    // SIGNAL_REPEATER_KEY_INACTIVE and the following keys
    s32 flagIndex;          // its flag in g_flagTable: it was activated
    s32 ordinal;            // its place among the level's repeaters, a mark of progress (LowerAssistForProgress)
    u8 reserved[8];
};

typedef char check_SignalRepeater[sizeof(SignalRepeater) == 0x5C0 ? 1 : -1];

void ResetFlagTable(FlagTable* table);
void SaveFlagTableSnapshot(FlagTable* table, s32 arrivalId, s32 arrivalScopeId);
void ReloadLevelFromCheckpoint(FlagTable* table);
void RestoreFlagTableSnapshot(FlagTable* table);
s32 TakeFlagTableIndex(FlagTable* table);
s32 TestFlagTableBit(FlagTable* table, s32 index);
void SetFlagTableBit(FlagTable* table, s32 index);
void ClearFlagTableBit(FlagTable* table, s32 index);
void LoadZoneShape(ZoneShape* self, BufferedStream* stream);
s32 IsPointInsideZoneShape(ZoneShape* self, const Vec4* point);
void InitSignalRepeater(SignalRepeater* self);
void LoadSignalRepeater(SignalRepeater* self, BufferedStream* stream);
void PostLoadSignalRepeater(SignalRepeater* self);
void StartSignalRepeater(SignalRepeater* self);
void CopySignalRepeater(SignalRepeater* self, SignalRepeater* src);
void UpdateSignalRepeater(SignalRepeater* self, f32 dt);
s32 HandleSignalRepeaterObjectEvent(SignalRepeater* self, ObjectEvent* ev);
void ActivateSignalRepeater(SignalRepeater* self);
void AddSignalRepeaterTriggerId(SignalRepeater* self, s32 id);
void AddSignalRepeaterAnimationId(SignalRepeater* self, s32 id);
void SetSignalRepeaterArrivalId(SignalRepeater* self, s32 id);

extern ObjectLink g_signalRepeaterLinks[];
extern FlagTable g_flagTable;

#endif
