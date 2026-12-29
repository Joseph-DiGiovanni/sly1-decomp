// SPDX-License-Identifier: CC0-1.0
// The guard squad, a group of guards that share one alert (GuardSquadState, agent_state.h): when one of
// them sees Sly they all come after him, and when none does any more they search where he was last
// seen, then calm down.
#ifndef GUARD_SQUAD_H
#define GUARD_SQUAD_H

#include "objects/base_object.h"
#include "objects/placed_object.h"
#include "math/value_range.h"

struct PlacedObject;
struct World;
struct Alarm;           // alarm.h
struct Agent;           // agent.h
struct SoundLevelEntry; // sound_level.h

#define GUARD_SQUAD_LIST_CAPACITY 16
#define GUARD_SQUAD_ALARM_CAPACITY 4

// The members, and the ids of those the level names by id (ResolveGuardSquadIds).
struct GuardSquadMembers {
    s32 count;
    Agent* found[GUARD_SQUAD_LIST_CAPACITY];
    s32 idCount;
    s32 ids[GUARD_SQUAD_LIST_CAPACITY];
};

// The objects that mark where the members search and which way they face there.
struct GuardSquadSearchSpots {
    s32 count;
    PlacedObject* found[GUARD_SQUAD_LIST_CAPACITY];
    s32 idCount;
    s32 ids[GUARD_SQUAD_LIST_CAPACITY];
};

struct GuardSquad : BaseObject {
    Vec4 lastSeenTargetPos;
    s32 state;              // a GuardSquadState
    f32 stateTime;          // the clock when the state last changed
    GuardSquadMembers members;
    GuardSquadSearchSpots searchSpots;
    s32 alarmCount;
    Alarm* alarms[GUARD_SQUAD_ALARM_CAPACITY]; // the alarms an alert sets off, silenced when the squad calms down
    s32 updateQueued;       // an update is queued for this frame
    s32 waitingStopGroupId; // the PatrolStop::groupId of the stops at which the members wait for each other, or OBJECT_ID_NONE
    SoundLevelEntry* alertSoundLevel; // the alert music's sound level, held while alerted
    s32 targetSeen;         // whether a member sees the target
};

typedef char check_GuardSquad[sizeof(GuardSquad) == 0x190 ? 1 : -1];

GuardSquad* CreateGuardSquad(World* world);
void InitGuardSquad(GuardSquad* self);
void AddGuardSquadMember(GuardSquad* self, Agent* member);
void AddGuardSquadMemberId(GuardSquad* self, s32 id);
void AddGuardSquadSearchSpotId(GuardSquad* self, s32 id);
void RemoveGuardSquadMember(GuardSquad* self, Agent* member);
void ResolveGuardSquadIds(GuardSquad* self);
void GroupGuardSquadPatrolStops(GuardSquad* self);
void QueueGuardSquadUpdate(GuardSquad* self);
PlacedObject* GetGuardSquadTarget(GuardSquad* self);
void UpdateGuardSquad(GuardSquad* self);
s32 ChooseGuardSquadState(GuardSquad* self);
s32 DoesAnyGuardSquadMemberSeeTarget(GuardSquad* self);
s32 AreGuardSquadMembersDoneSearching(GuardSquad* self);
void AddGuardSquadAlarm(GuardSquad* self, Alarm* alarm);
void SetGuardSquadAlarmStates(GuardSquad* self, s32 message);
void SetGuardSquadState(GuardSquad* self, s32 newState);
void AssignGuardSquadSearchSpots(GuardSquad* self);

extern ValueRange g_guardSearchTimeRange;
extern ValueRange g_guardAlertReactDelayRange;
extern ValueRange g_guardLoseTargetDelayRange;
extern f32 g_guardSquadSearchSpacing[];
extern ValueRange g_guardSquadSearchAngleJitter;
extern ValueRange g_guardSquadSearchRadiusScale[];

#endif
