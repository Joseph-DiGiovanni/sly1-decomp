// SPDX-License-Identifier: CC0-1.0
// The flag table, which keeps what a level remembers across a lost life, and Bentley's signal repeaters,
// the checkpoints that save it (SignalRepeater). The loading and the point test of the zone shapes, which
// trigger a repeater, are here too (LoadZoneShape, IsPointInsideZoneShape).
#include "common.h"
#include "player/controllable.h"
#include "world/world_load_request.h"
#include "ui/sprint_caption.h"
#include "system/list_iter.h"
#include "objects/signal_repeater.h"
#include "animation/animation.h"
#include "world/transform_object.h"
#include "world/world.h"
#include "objects/object_event.h"
#include "player/attack_kind.h"
#include "system/bit_array.h"
#include "ui/screen_fade.h"
#include "objects/class_id.h"
#include "objects/flag_table.h"
#include "vu0.h"
#include "objects/object_finder.h"
#include "system/list_walk.h"
#include "system/pad_pattern.h"
#include "objects/base_object.h"
#include "system/buffered_stream.h"
#include "physics/collider.h"
#include "physics/volume_tree.h"
#include "world/world_load.h"
#include "system/pad_input.h"
#include "objects/placed_object.h"
#include "objects/object_class.h"
#include "world/assist_controller.h"
#include "script/object_loading.h"
#include "animation/state_walker.h"
#include "sdk/memory_set.h"
#include "system/object_list.h"
#include "ui/screen_element.h"
#include "math/math_constants.h"
#include "objects/object_link.h"
#include "world/level_data_ids.h"

// FlagTable::point where there is none.
#define FLAG_TABLE_NO_POINT Vu0::FromFloats(F32_MAX, F32_MAX, F32_MAX)
// How far Sly must be from the trigger shape he last saved in before an active repeater saves again.
#define SIGNAL_REPEATER_REACTIVATE_DISTANCE 1000.0f
// How long the pad shakes at a hit on it.
#define SIGNAL_REPEATER_HIT_PAD_SECONDS 0.2f

ObjectLink g_signalRepeaterLinks[] = {
    { OBJECT_LINK_OPTIONAL, SIGNAL_REPEATER_GRAPH_ID, offsetof(SignalRepeater, stateGraph) },
};
FlagTable g_flagTable = { { 0 } };

void ResetFlagTable(FlagTable* table)
{
    table->nextIndex = 0;
    table->live.count = 0;
    FillMemory(table->live.bits, 0, sizeof(table->live.bits));
    table->changed = 0;
    Vu0::Q(table->point) = FLAG_TABLE_NO_POINT;
    FillMemory(&table->checkpoint, 0, sizeof(table->checkpoint));
    table->hasCheckpoint = 0;
    table->checkpoint.arrivalPointId = OBJECT_ID_NONE;
    table->checkpoint.arrivalScopeId = OBJECT_ID_NONE;
}

// Saves the flags, and where Sly arrives, for the next time the level is reloaded.
void SaveFlagTableSnapshot(FlagTable* table, s32 arrivalId, s32 arrivalScopeId)
{
    table->changed = 0;
    table->checkpoint.flags = table->live;
    table->checkpoint.arrivalPointId = arrivalId;
    table->checkpoint.arrivalScopeId = arrivalScopeId;
    table->hasCheckpoint = 1;
}

// Reloads the level after a lost life, from the last checkpoint or, without one, from the start.
void ReloadLevelFromCheckpoint(FlagTable* table)
{
    FadeRequest request;
    request.kind = FADE_REQUEST_KIND_LOAD_LEVEL;
    request.key = &g_worldLoadRequest.current;
    if (table->hasCheckpoint != 0) {
        request.arrivalPointId = table->checkpoint.arrivalPointId;
        request.arrivalScopeId = table->checkpoint.arrivalScopeId;
        request.flags = WORLD_LOAD_FLAG_RESTORE_CHECKPOINT | WORLD_LOAD_FLAG_SHOW_LIVES;
    } else {
        request.arrivalPointId = OBJECT_ID_NONE;
        request.arrivalScopeId = OBJECT_ID_NONE;
        request.flags = WORLD_LOAD_FLAG_SHOW_LIVES;
    }
    StartScreenFade(&g_screenFade, &request, SCREEN_FADE_STYLE_SLOW);
}

// Puts the saved flags back, before the reloaded level's objects take their flags again.
void RestoreFlagTableSnapshot(FlagTable* table)
{
    table->nextIndex = 0;
    table->live = table->checkpoint.flags;
    table->changed = 0;
}

// Returns the index of the next free flag. The objects take theirs in the order they are created, so each gets
// the same one when the level is loaded again.
s32 TakeFlagTableIndex(FlagTable* table)
{
    return ++table->nextIndex;
}

// Returns whether an object's flag is set, as a nonzero bit.
static inline s32 TestFlagBit(const FlagBits* flags, s32 index)
{
    return TestBit(flags->bits, index);
}

static inline void SetFlagBit(FlagBits* flags, s32 index)
{
    if (!TestFlagBit(flags, index)) {
        SetBit(flags->bits, index);
        flags->count++;
    }
}

static inline void ClearFlagBit(FlagBits* flags, s32 index)
{
    if (TestFlagBit(flags, index)) {
        ClearBit(flags->bits, index);
        flags->count--;
    }
}

s32 TestFlagTableBit(FlagTable* table, s32 index)
{
    return TestFlagBit(&table->live, index) != 0;
}

void SetFlagTableBit(FlagTable* table, s32 index)
{
    if (!TestFlagBit(&table->live, index)) {
        table->changed = 1;
    }
    SetFlagBit(&table->live, index);
}

void ClearFlagTableBit(FlagTable* table, s32 index)
{
    if (TestFlagBit(&table->live, index)) {
        table->changed = 1;
    }
    ClearFlagBit(&table->live, index);
}

// Reads a zone shape or a rat hole: its place, its volume and its properties.
void LoadZoneShape(ZoneShape* self, BufferedStream* stream)
{
    ReadStreamRotation(stream, &self->rot);
    ReadStreamVector3(stream, &self->pos);
    ReadVolumeTree(stream, &self->facePlaneCount, &self->facePlanes, &self->faceTreeNodeCount, &self->faceTree);
    ReadPropertyRecords(self, stream);
}

// Returns whether a point of the world lies inside the zone shape.
s32 IsPointInsideZoneShape(ZoneShape* self, const Vec4* point)
{
    Vec4 localPoint;
    ConvertPointIntoObjectFrame(self, point, &localPoint);
    return IsPointInsideFaceTree(self->faceTree, &localPoint);
}

void InitSignalRepeater(SignalRepeater* self)
{
    InitCollider(self);
    self->flagIndex = TakeFlagTableIndex(&g_flagTable);
    self->arrivalId = OBJECT_ID_NONE;
    self->ordinal = self->world->signalRepeaterCount++;
    SetColliderAnchors(self, ANCHOR_LOCKED, NULL, ANCHOR_LOCKED, NULL);
}

// Loads the repeater, and takes the trigger shapes and the animations out of its children.
void LoadSignalRepeater(SignalRepeater* self, BufferedStream* stream)
{
    LoadCollider(self, stream);
    ResolveObjectLinks(self, ARRAY_COUNT(g_signalRepeaterLinks), g_signalRepeaterLinks);

    // Bug: neither array's room is checked, here or where PostLoadSignalRepeater adds to them, so a fifth trigger shape
    // or animation is written past the end.
    ListWalk walk(&self->children);
    while (BaseObject* child = NextInList<BaseObject>(&walk)) {
        if (IsObjectOfKind(child, CLASS_ZONE_SHAPE)) {
            self->triggers[self->triggerCount++] = (ZoneShape*)child;
        } else if (IsObjectOfKind(child, CLASS_ANIMATION)) {
            self->animations[self->animationCount++] = (Animation*)child;
        } else {
            continue;
        }
        StartAndDetachObject(child);
    }
}

// Adds the animations and the trigger shapes the level names by id.
void PostLoadSignalRepeater(SignalRepeater* self)
{
    PostLoadPlacedObject(self);
    s32 i;
    for (i = 0; i < self->animationIdCount; i++) {
        Animation* animation = (Animation*)FindNearestObjectById(self->world, self->animationIds[i], self);
        if (animation) {
            self->animations[self->animationCount++] = animation;
        }
    }
    for (i = 0; i < self->triggerIdCount; i++) {
        ZoneShape* trigger = (ZoneShape*)FindNearestObjectById(self->world, self->triggerIds[i], self);
        if (trigger) {
            self->triggers[self->triggerCount++] = trigger;
        }
    }
}

void StartSignalRepeater(SignalRepeater* self)
{
    StartPlacedObject(self);
    for (s32 i = 0; i < self->animationCount; i++) {
        StartAndDetachObject(self->animations[i]);
    }
    for (s32 i = 0; i < self->triggerCount; i++) {
        StartAndDetachObject(self->triggers[i]);
    }
    // Its own arrival point, unless the level names another.
    if (self->arrivalId == OBJECT_ID_NONE) {
        ListWalk walk(&self->children);
        while (BaseObject* child = NextInList<BaseObject>(&walk)) {
            if (IsObjectOfKind(child, CLASS_ARRIVAL_POINT)) {
                self->arrivalId = GetGroupIdOrNone(child);
                if (self->arrivalId == OBJECT_ID_NONE) {
                    self->arrivalId = child->id;
                }
                self->arrivalPoint = child;
            }
        }
    } else {
        self->arrivalPoint = FindNearestObjectById(self->world, self->arrivalId, self);
    }
    if (self->stateGraph) {
        self->walker = CreateStateWalker(self->stateGraph, self, SIGNAL_REPEATER_KEY_INACTIVE, 0);
        if (TestFlagTableBit(&g_flagTable, self->flagIndex)) {
            SetStateWalkerTarget(self->walker, SIGNAL_REPEATER_KEY_ACTIVE_BEFORE);
        }
    }
}

void CopySignalRepeater(SignalRepeater* self, SignalRepeater* src)
{
    s32 ownFlagIndex = self->flagIndex;
    s32 ownOrdinal = self->ordinal;
    CopyCollider(self, src);
    self->flagIndex = ownFlagIndex;
    self->ordinal = ownOrdinal;
    for (s32 i = 0; i < self->animationCount; i++) {
        self->animations[i] = (Animation*)CreateObjectCopy(self->animations[i], self->world, self);
    }
    for (s32 i = 0; i < self->triggerCount; i++) {
        self->triggers[i] = (ZoneShape*)CreateObjectCopy(self->triggers[i], self->world, self);
    }
}

// Activates the repeater when Sly walks into one of its trigger shapes. An active one saves again only once
// another flag has changed and Sly has been far enough from the trigger shape he last saved in. There are no
// checkpoints in a Master Thief Sprint.
void UpdateSignalRepeater(SignalRepeater* self, f32 dt)
{
    UpdateCollider(self, dt);
    if (g_sprintCaption.state >= SPRINT_CAPTION_STATE_RUNNING) {
        self->desc->removeFromParent(self);
        return;
    }
    PlacedObject* player = GetActiveControllable();
    if (!player) {
        return;
    }
    if (TestFlagTableBit(&g_flagTable, self->flagIndex)) {
        if (g_flagTable.changed == 0) {
            return;
        }
        if (Vu0::DistanceXY(g_flagTable.point, player->worldPos) < SIGNAL_REPEATER_REACTIVATE_DISTANCE) {
            return;
        }
        Vu0::Q(g_flagTable.point) = FLAG_TABLE_NO_POINT;
    }
    for (s32 i = 0; i < self->triggerCount; i++) {
        ZoneShape* shape = self->triggers[i];
        if (IsPointInsideZoneShape(shape, &player->worldPos)) {
            GetObjectWorldPosition(shape, &g_flagTable.point);
            ActivateSignalRepeater(self);
            break;
        }
    }
}

// A hit from Sly activates it.
s32 HandleSignalRepeaterObjectEvent(SignalRepeater* self, ObjectEvent* ev)
{
    Controllable* player = GetActiveControllable();
    if (ev->source == player) {
        if ((ev->attackMask & ATTACK_KIND_PROJECTILE) == 0) {
            StartPadRecordPattern(&g_padRecord, PAD_PATTERN_INDEX_REPEATER_HIT, SIGNAL_REPEATER_HIT_PAD_SECONDS);
        }
        ActivateSignalRepeater(self);
        return 1;
    }
    return HandleColliderObjectEvent(self, ev);
}

// Saves the checkpoint: Sly comes back at its arrival point with the flags as they are now.
void ActivateSignalRepeater(SignalRepeater* self)
{
    LowerAssistForProgress(&g_assistController, self);
    s32 stateKey;
    if (self->walker) {
        stateKey = TestFlagTableBit(&g_flagTable, self->flagIndex) ? SIGNAL_REPEATER_KEY_REACTIVATED
                                                                   : SIGNAL_REPEATER_KEY_ACTIVATED;
    }
    SetFlagTableBit(&g_flagTable, self->flagIndex);
    // An arrival point under the repeater is looked up in the outermost group that holds both, or without one
    // in the repeater itself.
    s32 arrivalScopeId = OBJECT_ID_NONE;
    if (IsObjectDescendantOf(self->arrivalPoint, self)) {
        for (BaseObject* node = self; node; node = node->parent) {
            ObjectGroupRecord* record = node->groupRecord;
            if (record) {
                arrivalScopeId = record->groupId;
            }
        }
        if (arrivalScopeId == OBJECT_ID_NONE) {
            arrivalScopeId = self->id;
        }
    }
    SaveFlagTableSnapshot(&g_flagTable, self->arrivalId, arrivalScopeId);
    for (s32 i = 0; i < self->animationCount; i++) {
        CreateAnimationPlayerForObject(self->animations[i], NULL, 0.0f, 1.0f, 0, NULL);
    }
    if (self->walker) {
        SetStateWalkerTarget(self->walker, stateKey);
    }
}

// Bug: neither this nor AddSignalRepeaterAnimationId checks the room for ids, so a fifth is written past the end.
void AddSignalRepeaterTriggerId(SignalRepeater* self, s32 id)
{
    self->triggerIds[self->triggerIdCount++] = id;
}

void AddSignalRepeaterAnimationId(SignalRepeater* self, s32 id)
{
    self->animationIds[self->animationIdCount++] = id;
}

void SetSignalRepeaterArrivalId(SignalRepeater* self, s32 id)
{
    self->arrivalId = id;
}
