// SPDX-License-Identifier: CC0-1.0
// The swamp skiff of Piranha Lake and its piranhas (swamp_skiff.cpp).
#ifndef SWAMP_SKIFF_H
#define SWAMP_SKIFF_H

#include "characters/agent.h"
#include "objects/object_link.h"
#include "objects/placed_object.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"
#include "math/value_range.h"

struct Animation;
struct BodyContact;
struct BufferedStream;
struct Collider;
struct ObjectNotice;
struct PadRecord;
struct TimerElement;
struct EffectSource;  // triggered_effect.h
struct EffectSpawner; // effect_spawner.h
struct LiquidVolume;  // liquid_volume.h
struct PointObject;   // point_object.h
struct SpawnPoint;    // spawn_point.h
struct StateGraph;    // state_graph.h
struct StateWalker;   // state_machine.h
struct TikiTorch;     // tiki_torch.h
struct ZoneShape;     // transform_object.h

// A piranha of Piranha Lake (swamp_skiff.cpp): it leaps out of a spawn point into the lake,
// swims about and flees the swamp skiff, which runs it over for fuel.
struct Piranha : Agent {
    LiquidVolume* liquid;   // the water it is in, none while it leaps
    SpawnPoint* spawnPoint; // the spawn point it is coming out of
    s32 skiffNear;          // the skiff is close enough to flee from (CanPiranhaSeeTarget)
    u8 reserved[4];
};

#define SWAMP_SKIFF_GROUND_PROBE_COUNT 4

// The swamp skiff of Piranha Lake (swamp_skiff.cpp): Sly steers it with the left stick, runs
// piranhas over for fuel and lights the tiki torches with its flamethrower (Cross or Square) before
// the time is up.
struct SwampSkiff : Controllable {
    StateGraph* flamethrowerGraph;
    StateWalker* flamethrowerWalker; // ready or firing (FLAMETHROWER_KEY_READY)
    f32 heading;            // where it is steered
    f32 lastGroundTime;     // when it last lay on the water or a floor
    f32 push;               // the driving force the stick asks for
    f32 pushStrength;       // the one at a full push, and the speed it tops out at: one pair of
    f32 topSpeed;           // values on the water, one on a floor
    Vec4 groundNormal;      // the slope it lies on
    ZoneShape* runOverZone; // a piranha inside it is run over
    LiquidVolume* liquid;   // the water it is on
    BaseObject* flameZone;  // unused
    BaseObject* groundProbes[SWAMP_SKIFF_GROUND_PROBE_COUNT]; // the points under which groundNormal is measured
    PlacedObject* flamethrower;
    BaseObject* aheadTarget; // what the flamethrower points at with no torch to light
    TargetAimPoseSource* flamethrowerAim; // turns the flamethrower
    EffectSpawner* flameSpawner;
    BaseObject* spraySpawner; // the water thrown up behind it; unused
    PointObject* flameReachPoint; // a torch near it can be lit
    TikiTorch* targetTorch; // the torch the flames are going to
    EffectSource* aheadFlameEnd; // where the flames end with no torch to light
    s32 fuelShots;          // the shots left, one a piranha
    s32 litTorchCount;
    s32 torchCount;         // the torches of the level
    f32 timeLimit;          // 120 seconds at set-up
    f32 fireTime;           // when it last fired
    s32 piranhaCount;
    Piranha** piranhas;
    f32 nextPiranhaSpawnTime; // TIME_NEVER while every piranha is out
    ObjectList freeSpawnPoints; // the piranhas' spawn points (SpawnPoint::link)
    ObjectList usedSpawnPoints;
    StateGraph* stageGraph;
    StateWalker* stageWalker; // the stage of the game (SWAMP_SKIFF_STAGE_KEY_PLAYING)
};

typedef char check_Piranha[sizeof(Piranha) == 0xC20 ? 1 : -1];
typedef char check_SwampSkiff[sizeof(SwampSkiff) == 0x6C0 ? 1 : -1];

void InitSwampSkiff(SwampSkiff* self);
void LoadSwampSkiff(SwampSkiff* self, BufferedStream* stream);
void StartSwampSkiff(SwampSkiff* self);
void StepSwampSkiff(SwampSkiff* self, f32 dt);
s32 CanColliderCarrySwampSkiff(void* root, Collider* collider);
void UpdateSwampSkiff(SwampSkiff* self, f32 dt);
TikiTorch* FindUnlitTorchAhead(SwampSkiff* self);
void RaiseAssistForSwampSkiffFailure(SwampSkiff* self);
void EndSwampSkiffOnTimeout(TimerElement* timer, s32 event);
void HandleSwampSkiffActivation(SwampSkiff* self, s32 active);
void ControlSwampSkiff(SwampSkiff* self, PadRecord* pad, f32 dt);
void ShowSwampSkiffDisplays(SwampSkiff* self);
void SpawnPiranhaAtRandomPoint(SwampSkiff* self);
void ReleasePiranhaSpawnPoint(SwampSkiff* self, Piranha* piranha);
void ComputeSwampSkiffContactMaterial(SwampSkiff* self, BodyContact* contact);
void ApplySwampSkiffLiquidContact(SwampSkiff* self, LiquidVolume* liquid, f32 dt);
void HandleSwampSkiffNotification(SwampSkiff* self, s32 kind, ObjectNotice* notice);
void StartPiranha(Piranha* self);
void StepPiranha(Piranha* self, f32 dt);
s32 ChoosePiranhaState(Piranha* self);
void UpdatePiranhaGoal(Piranha* self, s32 onEntry);
void LeavePiranhaState(Piranha* self, s32 nextState);
void EnterPiranhaState(Piranha* self, s32 oldState, Animation* clip);
void UpdatePiranhaState(Piranha* self);
void HandlePiranhaNotification(Piranha* self, s32 kind, ObjectNotice* notice);
void UpdatePiranha(Piranha* self, f32 dt);
s32 CanPiranhaAttackTarget(Piranha* self);
s32 CanPiranhaSeeTarget(Piranha* self);
void StartTikiTorch(TikiTorch* self);

extern f32 g_swampSkiffAfloatTopSpeed;
extern f32 g_swampSkiffAfloatPushStrength;
extern f32 g_swampSkiffFloorTopSpeed;
extern f32 g_swampSkiffFloorPushStrength;
extern s32 g_swampSkiffMaxFuelShots;
extern ObjectLink g_swampSkiffLoadLinks[];
extern ObjectLink g_swampSkiffStartLinks[];
extern RampProfile g_swampSkiffTurnRamp;
extern PaddedQuadratic g_swampSkiffDriveTurnCurve;
extern f32 g_swampSkiffCoastTime;
extern PaddedQuadratic g_swampSkiffCoastDriveCurve;
extern f32 g_swampSkiffProbeTop;
extern f32 g_swampSkiffProbeBottom;
extern f32 g_swampSkiffTorchLookaheadTime;
extern f32 g_swampSkiffTorchMaxAngle;
extern f32 g_swampSkiffTorchSearchRange;
extern f32 g_swampSkiffTorchLightDelay;
extern f32 g_piranhaSpawnInterval;
extern f32 g_swampSkiffContactBounce;
extern f32 g_swampSkiffContactFriction;
extern f32 g_swampSkiffContactNormalGainBias;
extern SpringGains g_swampSkiffContactVelocityGain;
extern SpringGains g_swampSkiffContactSpinGain;
extern f32 g_piranhaMaxAcceleration;
extern PaddedQuadratic g_piranhaAccelTurnCurve;
extern f32 g_piranhaWanderMinDistance;
extern PaddedQuadratic g_piranhaAnimSpeedCurve;
extern ValueRange g_piranhaAnimSpeedRange;
extern PaddedQuadratic g_piranhaAssistAnimSpeedCurve;
extern ValueRange g_piranhaAssistAnimSpeedRange;
extern f32 g_piranhaLoseSightDistance;
extern f32 g_piranhaSightDistance;
extern ObjectLink g_tikiTorchLinks[];
extern SwampSkiff* g_swampSkiff;

#endif
