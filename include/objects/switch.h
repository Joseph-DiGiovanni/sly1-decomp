// SPDX-License-Identifier: CC0-1.0
// Switch: a collider that turns on and off by its kind (SwitchKind) and drives other
// objects through its trigger: a door opens, a guard's walker changes state, a scene starts.
//
// Trigger is the on and off state, with what turning on and off does. The trigger volume (trigger_volume.h) has one
// too.
#ifndef SWITCH_H
#define SWITCH_H

#include "physics/collider.h"
#include "characters/walker_target.h"

struct BaseObject;
struct Collider;
struct Mat3;
struct ObjectEvent;
struct ScriptListBuilder;
struct TriggerVolume;
struct Vec4;
struct WalkerTarget;
struct World;
struct Animation;
struct BufferedStream;
struct HookSpot;

#define TRIGGER_CLIP_CAPACITY 16
#define TRIGGER_WALKER_TARGET_CAPACITY 8

struct TriggerIdList {
    s32 count;
    s32 values[TRIGGER_CLIP_CAPACITY];
};

struct TriggerClipList {
    s32 count;
    BaseObject* values[TRIGGER_CLIP_CAPACITY]; // Animation objects
};

// The clips one side of a trigger plays: the ids the level lists, and the objects found for them.
struct TriggerClips {
    TriggerIdList ids;
    TriggerClipList clips;
};

// Trigger::sides.
enum TriggerSide {
    TRIGGER_SIDE_ON = 0,        // played on turning on
    TRIGGER_SIDE_OFF = 1,       // played on turning off
    TRIGGER_SIDE_COUNT = 2,
};

// Trigger::mode (SetTriggerMode).
enum TriggerMode {
    TRIGGER_MODE_UNSET = -1,    // before the first SetTriggerMode
    TRIGGER_MODE_OFF = 0,
    TRIGGER_MODE_ON = 1,        // reached from off, turns the trigger on
    TRIGGER_MODE_DONE = 2,      // turned on; resets after Trigger::duration
    TRIGGER_MODE_FROZEN = 3,    // only a script changes it
    TRIGGER_MODE_RESETTING = 4, // a switch on its way back to off or on
};

struct Trigger {
    u8 reserved[4];
    Collider* owner;        // the switch or volume it is in
    TriggerClips sides[TRIGGER_SIDE_COUNT];
    f32 clipSpeed;          // the speed its clips play at
    s32 persistent;         // set, it stays on across reloads (StartTrigger)
    s32 flagIndex;          // its flag-table bit: turned on, when persistent
    f32 modeStartTime;      // the clock when the mode was set
    f32 duration;           // the seconds it stays done; negative, for good
    s32 mode;               // a TriggerMode
    u8 modeReserved[4];
    s32 silent;             // set, turning on plays no sound
    s32 reversed;           // set, a clip starts from the end it plays away from, not from where it is
    s32 staysOn;            // set, turning on leaves it on instead of done
    s32 sequenceId;         // the step sequence turning on starts and turning off resets, or OBJECT_ID_NONE
    u8 sequenceReserved[4];
    s32 walkerTargetCount;
    WalkerTarget walkerTargets[TRIGGER_WALKER_TARGET_CAPACITY];
};

// Switch::kind: what turns a switch on. The game's levels place the last three.
enum SwitchKind {
    SWITCH_KIND_SLIDER = 0,         // pushed along a line of point markers; on at the second one
    SWITCH_KIND_LEVER = 1,          // turned on a hinge between two rotation markers; on at the second one
    SWITCH_KIND_PRESSURE_PLATE = 2, // on while an object that passes its filters touches it
    SWITCH_KIND_STRUCK = 3,         // turned on by an attack
    SWITCH_KIND_HOOK = 4,           // on while Sly swings on its hook
};

#define SWITCH_FILTER_CAPACITY 8        // each of the four lists of a pressure plate's filters
#define SWITCH_SLIDE_POINT_CAPACITY 8

struct Switch : Collider {
    s32 kind;               // a SwitchKind
    Trigger trigger;
    // What may press a pressure plate (PassesSwitchFilters). A list of what counts, when it has
    // entries, takes the place of the list of what does not.
    s32 includedIdCount;
    s32 includedIds[SWITCH_FILTER_CAPACITY];
    s32 excludedIdCount;
    s32 excludedIds[SWITCH_FILTER_CAPACITY];
    s32 includedKindCount;
    s32 includedKinds[SWITCH_FILTER_CAPACITY];
    s32 excludedKindCount;
    s32 excludedKinds[SWITCH_FILTER_CAPACITY];
    s32 targetIndex;        // the end a slider or lever springs toward: 0 off, 1 on
    s32 slidePointCount;
    u8 slideReserved[8];
    union {
        Vec4 slidePoints[SWITCH_SLIDE_POINT_CAPACITY]; // a slider's points in its parent's frame, the off end first
        struct {
            u8 leverReserved[32];
            s32 leverRotationCount;
            u8 leverCountReserved[12];
            Mat3 leverRotations[2]; // a lever's rotations in its parent's frame, the off end first
        };
    };
    // The two planes that stop a slider at its first two points and a lever at its end rotations
    // (RebuildSwitchLimitContacts), their normals facing each other, into the range allowed.
    Vec4 testPoint;         // the point of a lever tested against them, in its own frame
    Vec4 limitNormals[2];
    HookSpot* hook;         // a hook switch's hook
};

typedef char check_Trigger[sizeof(Trigger) == 0x1CC ? 1 : -1];
typedef char check_Switch[sizeof(Switch) == 0x890 ? 1 : -1];

void FindTriggerClips(World* world, TriggerClips* side, BaseObject* context);
s32 IsObjectInIdList(TriggerIdList* list, BaseObject* object);
bool AddTriggerClip(TriggerClips* side, BaseObject* clip);
bool AddTriggerClipId(TriggerIdList* list, s32 id);
void InitTrigger(Trigger* self);
void LoadTrigger(Trigger* self, Collider* collider);
void StartTrigger(Trigger* self);
void RestoreTrigger(Trigger* self, s32 requeued);
void SetTriggerWalkerTarget(Trigger* self, s32 isOn, s32 id, s32 graphId, s32 state);
void SetTriggerMode(Trigger* self, s32 mode);
s32 SetWalkerTargetState(WalkerTarget* table, s32 capacity, s32* count, s32 isOn, s32 id, s32 graphId, s32 state);
void SendWalkersToTargets(World* self, s32 count, WalkerTarget* targets, BaseObject* context, s32 isOn);
void RunTriggerSide(Trigger* self, s32 side, s32 seekToEnd, s32 restored);
void TurnTriggerOn(Trigger* self, s32 seekToEnd, s32 restored);
void TurnTriggerOff(Trigger* self, s32 seekToEnd);
void InitSwitch(Switch* self);
void LoadSwitch(Switch* self, BufferedStream* stream);
void AddSwitchSlidePoint(Switch* self, BaseObject* marker, Vec4* position);
void AddSwitchLeverRotation(Switch* self, BaseObject* marker, Mat3* rotation);
void StartSwitch(Switch* self);
void CopySwitch(Switch* self, Switch* src);
void SetSwitchMode(Switch* self, s32 mode);
s32 PassesSwitchFilters(Switch* self, BaseObject* object);
s32 FindNearestSwitchSlidePoint(Switch* self, f32* distance);
s32 FindNearestSwitchLeverRotation(Switch* self, f32* angle);
void StepSwitch(Switch* self, f32 dt);
void RebuildSwitchLimitContacts(Switch* self);
void UpdateSwitch(Switch* self, f32 dt);
s32 HandleSwitchObjectEvent(Switch* self, ObjectEvent* ev);
void InitTriggerVolume(TriggerVolume* self);
void LoadTriggerVolume(TriggerVolume* self, BufferedStream* stream);
void StartTriggerVolume(TriggerVolume* self);
void CopyTriggerVolume(TriggerVolume* self, TriggerVolume* src);
void SetTriggerVolumeMode(TriggerVolume* self, s32 mode);
void UpdateTriggerVolume(TriggerVolume* self, f32 dt);
s32 ListTriggerVolumeInside(TriggerVolume* self, ScriptListBuilder* builder);
void AddTriggerOnClipId(Trigger* trigger, Collider* owner, s32 id);
void AddSwitchOnClipId(Switch* self, s32 id);
void AddTriggerVolumeOnClipId(TriggerVolume* self, s32 id);
void AddTriggerOffClipId(Trigger* trigger, Collider* owner, s32 id);
void AddSwitchOffClipId(Switch* self, s32 id);
void AddTriggerVolumeOffClipId(TriggerVolume* self, s32 id);
void AddSwitchIncludedId(Switch* self, s32 id);
void AddSwitchExcludedId(Switch* self, s32 id);
void AddSwitchIncludedKind(Switch* self, s32 kind);
void AddSwitchExcludedKind(Switch* self, s32 kind);
void AddTriggerVolumeWatchedId(TriggerVolume* self, s32 id);
void SetSwitchWalkerTarget(Switch* self, s32 isOn, s32 id, s32 graphId, s32 state);
void SetTriggerVolumeWalkerTarget(TriggerVolume* self, s32 isOn, s32 id, s32 graphId, s32 state);
extern s32 g_discSectorCheckState;

#endif
