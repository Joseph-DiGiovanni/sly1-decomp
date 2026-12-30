// SPDX-License-Identifier: CC0-1.0
// Treasure in the Depths (chest_hunt.cpp): Submarine (g_submarineClass), the submarine Sly drives
// (the left stick moves it, the right one turns its gun and fires it), and the functions of the chest
// hunt it plays in (ChestHuntManager: chest_hunt_manager.h).
#ifndef CHEST_HUNT_H
#define CHEST_HUNT_H

#include "player/controllable.h"
#include "objects/object_link.h"
#include "math/ramp_profile.h"

struct ActiveSetItem;
struct BodyContact;
struct BufferedStream;
struct ChestHuntKeyHolder;
struct ChestHuntTuning;
struct Collider;
struct Crab;
struct ImpulseRow;
struct ObjectEvent;
struct ObjectNotice;
struct PadRecord;
struct SpawnPoint;
struct TreasureChest;
struct Vec4;
struct Animation;          // animation.h
struct AnimationPlayer;    // pose_source.h
struct ChestHuntManager;   // chest_hunt_manager.h
struct EffectSpawner;      // effect_spawner.h
struct PlayingSound;       // playing_sound.h
struct StateGraph;         // state_graph.h
struct StateWalker;        // state_machine.h

// The submarine's states (Submarine::state).
enum SubmarineState {
    SUBMARINE_STATE_NONE = -1,     // before the first state
    SUBMARINE_STATE_IDLE = 0,      // the left stick is released
    SUBMARINE_STATE_MOVING = 1,
    SUBMARINE_STATE_STARTING = 2,  // its start animation brings it into the arena
    SUBMARINE_STATE_EXITING = 3,   // its exit animation takes it out as the level fades
};

#define SUBMARINE_WAKE_SPAWNER_CAPACITY 3
struct Submarine : Controllable {
    s32 state;              // a SubmarineState
    s32 aimState;           // the gun's SubmarineAimState (chest_hunt.cpp)
    f32 heading;            // where the left stick points
    f32 moveStickLength;    // how far it is pushed
    f32 aimHeading;         // where the right stick points
    f32 aimStickLength;     // how far it is pushed
    f32 topSpeed;           // the speed at a full push
    Vec4 moveVelocity;      // the velocity the left stick asks for
    StateGraph* stateGraph;
    StateWalker* stateWalker; // follows state
    PlayingSound* engineSound;
    PlacedObject* gun;      // turned toward aimHeading
    StateGraph* aimStateGraph;
    StateWalker* aimStateWalker; // follows aimState
    PlayingSound* gunSound;
    EffectSpawner* leftGunSpawner; // fires the left barrel's shots
    EffectSpawner* rightGunSpawner; // and the right barrel's
    BaseObject* wakeRoot;   // the bubbles behind it hang under it
    s32 wakeSpawnerCount;
    EffectSpawner* wakeSpawners[SUBMARINE_WAKE_SPAWNER_CAPACITY];
    ChestHuntManager* chestHunt; // the manager whose hunt it plays; without one it leaves the level at start
    Animation* exitAnimation;
    Animation* startAnimation;
    AnimationPlayer* stateAnimPlayer; // the player of either
    s32 stateAnimDone;      // set when it ends
};

typedef char check_Submarine[sizeof(Submarine) == 0x690 ? 1 : -1];

void InitSubmarine(Submarine* self);
void LoadSubmarine(Submarine* self, BufferedStream* stream);
void StartSubmarine(Submarine* self);
void ControlSubmarine(Submarine* self, PadRecord* pad, f32 dt);
void UpdateSubmarine(Submarine* self, f32 dt);
void ReadSubmarineInput(Submarine* self, PadRecord* pad);
s32 ChooseSubmarineState(Submarine* self);
void SetSubmarineState(Submarine* self, s32 state);
s32 ChooseSubmarineAimState(Submarine* self);
void SetSubmarineAimState(Submarine* self, s32 state);
void HandleSubmarineNotification(Submarine* self, s32 kind, ObjectNotice* notice);
void StepSubmarine(Submarine* self, f32 dt);
void ResolveSubmarineContact(Submarine* self, BodyContact* contact, s32 index);
void ComputeSubmarineContactMaterial(Submarine* self, BodyContact* contact);
void ComputeSubmarineImpulseResponse(Submarine* self, s32 mode, BodyContact* contact, s32 side, ActiveSetItem* item,
                                     ImpulseRow* row);
s32 IsSubmarineCameraFree(void);
void InitChestHuntManager(ChestHuntManager* self);
void SetChestHuntChestTemplateId(ChestHuntManager* self, s32 id);
void SetChestHuntCrabTemplateId(ChestHuntManager* self, s32 id);
void SetChestHuntSubmarineId(ChestHuntManager* self, s32 id);
void SetChestHuntKeyHolderId(ChestHuntManager* self, s32 id);
void AddChestHuntTubeId(ChestHuntManager* self, s32 id);
s32 GetCurrentChestHuntVariant(void);
void ResolveChestHuntManagerLinks(ChestHuntManager* self);
void StartChestHuntManager(ChestHuntManager* self);
void UpdateChestHuntManager(ChestHuntManager* self, f32 dt);
void ShowChestHuntCount(ChestHuntManager* self);
s32 ChooseChestHuntState(ChestHuntManager* self);
void SetChestHuntState(ChestHuntManager* self, s32 state);
void DropTreasureChest(ChestHuntManager* self);
void ReleaseCrabFromTube(ChestHuntManager* self);
void UpdateChestHuntTuning(ChestHuntManager* self, f32 progress);
void RemoveOpenedTreasureChest(ChestHuntManager* self, TreasureChest* chest);
void ReleaseCrabTube(ChestHuntManager* self, Crab* crab);
void GrabChestWithCrab(ChestHuntManager* self, Crab* crab);
void DropChestFromCrab(ChestHuntManager* self, Crab* crab);
void ActivateCrabTube(ChestHuntManager* self, Crab* crab);
void DeliverChestWithCrab(ChestHuntManager* self, Crab* crab);
void RemoveHitCrab(ChestHuntManager* self, Crab* crab);
s32 PairCrabWithNearestChest(ChestHuntManager* self, Crab* crab);
void LinkCrabAndChest(ChestHuntManager* self, Crab* crab, TreasureChest* chest);
s32 PairChestWithNearestCrab(ChestHuntManager* self, TreasureChest* chest);
s32 AssignNearestTubeToCrab(ChestHuntManager* self, Crab* crab);
void ChooseCrabRoamPoint(ChestHuntManager* self, Crab* crab);
ChestHuntTuning* GetChestHuntTuning(ChestHuntManager* self);
void InitCrab(Crab* self);
void LoadCrab(Crab* self, BufferedStream* stream);
void CopyCrab(Crab* self, Crab* src);
void StartCrab(Crab* self);
void UpdateCrab(Crab* self, f32 dt);
void SteerCrabTowardPoint(Crab* self, Vec4* goal, s32 backwards);
s32 ChooseCrabState(Crab* self);
void SetCrabState(Crab* self, s32 state);
s32 HandleCrabHit(Crab* self, ObjectEvent* ev);
TreasureChest* FindTouchedTreasureChest(Collider* self);
void InitTreasureChest(TreasureChest* self);
void LoadTreasureChest(TreasureChest* self, BufferedStream* stream);
void CopyTreasureChest(TreasureChest* self, TreasureChest* src);
void StartTreasureChest(TreasureChest* self);
void UpdateTreasureChest(TreasureChest* self, f32 dt);
void StepTreasureChest(TreasureChest* self, f32 dt);
void ComputeTreasureChestContactMaterial(TreasureChest* self, BodyContact* contact);
s32 ApplyTreasureChestHit(TreasureChest* self, ObjectEvent* ev);
s32 ChooseTreasureChestState(TreasureChest* self);
void SetTreasureChestState(TreasureChest* self, s32 state);
void InitSpawnPoint(SpawnPoint* self);
void LoadSpawnPoint(SpawnPoint* self, BufferedStream* stream);
void CopySpawnPoint(SpawnPoint* self, SpawnPoint* src);
void StartSpawnPoint(SpawnPoint* self);
void UpdateSpawnPoint(SpawnPoint* self, f32 dt);
s32 GetSpawnPointState(SpawnPoint* self);
void SetSpawnPointState(SpawnPoint* self, s32 state);
void InitChestHuntKeyHolder(ChestHuntKeyHolder* self);
void LoadChestHuntKeyHolder(ChestHuntKeyHolder* self, BufferedStream* stream);
void StartChestHuntKeyHolder(ChestHuntKeyHolder* self);
void UpdateChestHuntKeyHolder(ChestHuntKeyHolder* self, f32 dt);
void SetChestHuntKeyHolderState(ChestHuntKeyHolder* self, s32 state);
s32 ChooseChestHuntKeyHolderState(ChestHuntKeyHolder* self);

extern ObjectLink g_submarineLoadLinks[];
extern ObjectLink g_submarineStartLinks[];
extern RampProfile g_submarineTurnRamp;
extern ObjectLink g_crabLinks[];
extern ObjectLink g_treasureChestLoadLinks[];
extern ObjectLink g_treasureChestStartLinks[];
extern RampProfile g_treasureChestTurnRamp;
extern s32 g_treasureChestStateKeys[];
extern ObjectLink g_spawnPointLinks[];
extern s32 g_spawnPointStateKeys[];
extern ObjectLink g_chestHuntKeyHolderLinks[];

#endif
