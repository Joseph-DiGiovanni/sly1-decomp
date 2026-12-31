// SPDX-License-Identifier: CC0-1.0
// The vehicle: its set-up, its physics on four sprung wheels, and the driving of one that follows a path by
// itself, which keeps a pace, picks a line past the others and steers; the particles of its wheels, its nitros,
// its way past the race's markers, and the sounds of its engine and tires; then its update and the player's
// control of it, its contacts and collisions, its drawing, its screen elements, and its race: path, markers,
// mode and reset.
#include "common.h"
#include "objects/class_id.h"
#include "system/game_clock.h"
#include "vu0.h"
#include "characters/agent.h"
#include "minigames/vehicle.h"
#include "math/shapes.h"
#include "ui/screen_element.h"
#include "objects/object_link.h"
#include "world/world.h"
#include "math/value_range.h"
#include "objects/path_curve_object.h"
#include "fpu.h"
#include "math/heading_direction.h"
#include "objects/object_finder.h"
#include "world/level_data_ids.h"
#include "audio/sound_effect_id.h"
#include "physics/collider.h"
#include "system/block_copy.h"
#include "math/matrix.h"
#include "objects/path_curve.h"
#include "objects/placed_object.h"
#include "animation/state_machine.h"
#include "player/controllable.h"
#include "math/math_helpers.h"
#include "math/vector_math.h"
#include "objects/point_object.h"
#include "audio/sound_system.h"
#include "libm/arctangent_of_ratio.h"
#include "world/global_tables.h"
#include "math/math_constants.h"
#include "math/scalar_math.h"
#include "math/scaled_quadword.h"
#include "libm.h"
#include "math/mul_rotation.h"
#include "world/game_progress.h"
#include "animation/state_graph.h"
#include "effects/effect_spawner.h"
#include "objects/object_message.h"
#include "objects/checkpoint.h"
#include "world/difficulty.h"
#include "sdk/memory_set.h"
#include "system/pad_record.h"
#include "minigames/chicken_hunt.h"
#include "objects/explosive.h"
#include "objects/breakable.h"
#include "camera/camera.h"
#include "objects/base_object.h"
#include "physics/collider_contact.h"
#include "physics/collider_span.h"
#include "world/transform_object.h"
#include "system/pad_input.h"
#include "objects/object_class.h"
#include "render/placed_object_model.h"
#include "script/script_builtins.h"
#include "ui/element_stack.h"
#include "characters/agent_state.h"
#include "objects/faded_transform.h"
#include "ui/movie_player.h"
#include "characters/character.h"
#include "script/world_builtins.h"
#include "audio/sound_effect.h"

// How far the sounds of the engine and the tires are heard, and up to where at full volume.
#define VEHICLE_SOUND_FAR_RANGE 6000.0f
#define VEHICLE_SOUND_NEAR_RANGE 1000.0f
// How near the driver a pickup must come to be collected.
#define VEHICLE_PICKUP_REACH_RADIUS 200.0f

f32 g_pathLookAhead = 850.0f;
s32 g_vehicleTallyGoal = 60;
f32 g_nitroBoostTime = 1.25f;
f32 g_nitroCooldown = 0.75f;
PaddedQuadratic g_nitroSpeedCurve = { { 1.35f, 0.0f, -0.35f } };
ValueRange g_nitroSpeedRange = { 1.0f, 1.35f };
PaddedQuadratic g_nitroGripCurve = { { 1.5f, 0.0f, -0.5f } };
ValueRange g_nitroGripRange = { 1.0f, 1.5f };
PaddedQuadratic g_nitroAccelCurve = { { 9000.0f, 0.0f, -9000.0f } };
ValueRange g_nitroAccelRange = { 0.0f, 9000.0f };
PaddedQuadratic g_nitroEffectFadeCurve = { { 1.0f, -1.0f, 0.0f } };
// The base paces of a vehicle until the level sets them: top speed all the way.
VehicleBasePaces g_vehicleDefaultPaces = {
    { { { 1.0f, 0.0f, 0.0f } }, { 1.0f, 1.0f } },
    { { { 1.0f, 0.0f, 0.0f } }, { 1.0f, 1.0f } }
};
PaddedQuadratic g_vehicleDefaultAssistCurve = { { 0.0f, 1.0f, 0.0f } };
ObjectLink g_vehicleLinks[] = {
    { OBJECT_LINK_NO_START, VEHICLE_FRONT_RIGHT_WHEEL_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_RIGHT].part) },
    { OBJECT_LINK_NO_START, VEHICLE_FRONT_LEFT_WHEEL_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_LEFT].part) },
    { OBJECT_LINK_NO_START, VEHICLE_REAR_RIGHT_WHEEL_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_RIGHT].part) },
    { OBJECT_LINK_NO_START, VEHICLE_REAR_LEFT_WHEEL_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_LEFT].part) },
    { 0, VEHICLE_FRONT_RIGHT_STRUT_TOP_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_RIGHT].strutTop) },
    { 0, VEHICLE_FRONT_LEFT_STRUT_TOP_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_LEFT].strutTop) },
    { 0, VEHICLE_REAR_RIGHT_STRUT_TOP_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_RIGHT].strutTop) },
    { 0, VEHICLE_REAR_LEFT_STRUT_TOP_ID, offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_LEFT].strutTop) },
    { OBJECT_LINK_NO_START | OBJECT_LINK_OPTIONAL, VEHICLE_FRONT_RIGHT_SUSPENSION_ID,
      offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_RIGHT].suspensionBone) },
    { OBJECT_LINK_NO_START | OBJECT_LINK_OPTIONAL, VEHICLE_FRONT_LEFT_SUSPENSION_ID,
      offsetof(Vehicle, wheels[VEHICLE_WHEEL_FRONT_LEFT].suspensionBone) },
    { OBJECT_LINK_NO_START | OBJECT_LINK_OPTIONAL, VEHICLE_REAR_RIGHT_SUSPENSION_ID,
      offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_RIGHT].suspensionBone) },
    { OBJECT_LINK_NO_START | OBJECT_LINK_OPTIONAL, VEHICLE_REAR_LEFT_SUSPENSION_ID,
      offsetof(Vehicle, wheels[VEHICLE_WHEEL_REAR_LEFT].suspensionBone) },
    { 0, VEHICLE_SHADOW_ID, offsetof(Vehicle, shadow) },
    { OBJECT_LINK_OPTIONAL, VEHICLE_FRONT_AXLE_ID, offsetof(Vehicle, frontAxle) },
    { OBJECT_LINK_OPTIONAL, VEHICLE_REAR_AXLE_ID, offsetof(Vehicle, rearAxle) },
    { OBJECT_LINK_OPTIONAL, VEHICLE_GRAPH_ID, offsetof(Vehicle, walkerGraph) },
    { OBJECT_LINK_OPTIONAL, VEHICLE_BUMPER_ID, offsetof(Vehicle, bumper) },
    { OBJECT_LINK_SEARCH_UNATTACHED | OBJECT_LINK_OPTIONAL, VEHICLE_NITRO_EFFECT_ID, offsetof(Vehicle, nitroEffect) },
    { OBJECT_LINK_SEARCH_UNATTACHED, VEHICLE_SPIN_EMITTER_ID, offsetof(Vehicle, spinEmitter) },
    { OBJECT_LINK_SEARCH_UNATTACHED, VEHICLE_TRAIL_EMITTER_ID, offsetof(Vehicle, trailEmitter) }
};
f32 g_uprightSteerDelay = 1.0f;
f32 g_pushRecoveryTime = 2.0f;
PaddedQuadratic g_uprightGains = { { 0.0f, 30.0f, 3.0f } };
PaddedQuadratic g_wheelTrailCurve = { { 0.0f, 0.01f, 0.0f } };
ValueRange g_wheelTrailRange = { 0.0f, 45.0f };
f32 g_suspensionDampingGain = 15.0f;
f32 g_suspensionSpringGain = 90.0f;
PaddedQuadratic g_suspensionDampingCurve = { { 0.0f, 0.25f, 0.75f } };
PaddedQuadratic g_suspensionSpringCurve = { { 0.0f, 0.0f, 1.0f } };
PaddedQuadratic g_airSpinDampingCurve = { { 0.0f, 0.0f, 1.0f } };
PaddedQuadratic g_airSpinDampingGains = { { 0.0f, 2.5f, 0.25f } };
f32 g_fullWheelLoad = 6000.0f;
f32 g_gripLimitCap = 11250.0f;
f32 g_steerRateGain = 7.0f;
f32 g_steerSpeedCap = 2500.0f;
PaddedQuadratic g_steerSpeedCurve = { { 1.0f, -1.0f, 0.0f } };
PaddedQuadratic g_headingAlignCurve = { { 0.5f, 1.0f, 0.0f } };
ValueRange g_headingAlignRange = { 0.5f, 1.0f };
RampProfile g_speedRampBelow = { 4000.0f, 0.0f, 2.0f, 0.0f };
RampProfile g_speedRampAbove = { 2000.0f, 0.0f, 1.0f, 0.0f };
PaddedQuadratic g_wheelSpinCurve = { { 0.0f, 0.03333333f, 0.0f } };
ValueRange g_wheelSpinRange = { 0.0f, 50.0f };
f32 g_forceLeverDrop = -10.0f;
RampProfile g_paceRamp = { 0.05f, 0.0f, 0.25f, 0.0f };
ValueRange g_paceChangeInterval = { 1.5f, 2.5f };
PaddedQuadratic g_avoidSpanCurve = { { 1000.0f, -0.5f, 0.0f } };
ValueRange g_avoidSpanRange = { 0.0f, 625.0f };
ValueRange g_sideOffsetRange = { -1300.0f, 1300.0f };
RampProfileHead g_sideOffsetRamp = { 1125.0f, 0.0f, 0.1f };
f32 g_turnProbeLength = 750.0f;
f32 g_cornerSpeedFactor[] = { 1.0f, 0.0f }; // the second is unused
RampProfileHead g_steerAngleRamp = { 8.0f, 0.0f, 0.25f };
f32 g_steerAngleLimit = 0.7f;
f32 g_steerAngleGain = 0.5f;

void InitVehicle(Vehicle* self)
{
    InitControllable(self);
    self->rearWheelRadius = 50.0f;
    self->frontWheelRadius = 50.0f;
    self->maxSpeed = 3000.0f;
    self->sideLimit = 1300.0f;
    self->grip = 2.0f;
    self->lapCount = 3;
    self->assistCurve = g_vehicleDefaultAssistCurve;
    CopyMemory(&self->basePaces, &g_vehicleDefaultPaces, sizeof(self->basePaces));
    ResetVehicle(self);
}

// Starts a sound that moves with the vehicle.
static inline void StartVehicleSound(Vehicle* self, s32 id, PlayingSound** sound)
{
    const f32& farRange = VEHICLE_SOUND_FAR_RANGE;
    const f32& nearRange = VEHICLE_SOUND_NEAR_RANGE;
    const f32& volume = 1.0f;
    const f32& pitch = 0.0f;
    const f32& dopplerScale = 0.5f;
    StartSoundEffect(id, sound, self, NULL, farRange, nearRange, volume, pitch, dopplerScale, NULL, NULL);
}

// Starts the sounds of the engine and of sliding, in the levels whose sound bank has them.
static inline void StartVehicleSounds(Vehicle* self)
{
    s32 revSound;
    s32 idleSound;
    s32 slideSound;
    // The engine of a rival sounds different from the player's
    switch (g_currentWorld->soundBank) {
    case 3:
        revSound = self->enabled ? SOUND_EFFECT_BANK3_VEHICLE_ENGINE_REV_PLAYER
                                 : SOUND_EFFECT_BANK3_VEHICLE_ENGINE_REV_RIVAL;
        idleSound = SOUND_EFFECT_BANK3_VEHICLE_ENGINE_IDLE;
        slideSound = SOUND_EFFECT_BANK3_VEHICLE_SLIDE;
        break;
    case 5:
        revSound = self->enabled ? SOUND_EFFECT_BANK5_VEHICLE_ENGINE_REV_PLAYER
                                 : SOUND_EFFECT_BANK5_VEHICLE_ENGINE_REV_RIVAL;
        idleSound = SOUND_EFFECT_BANK5_VEHICLE_ENGINE_IDLE;
        slideSound = SOUND_EFFECT_BANK5_VEHICLE_SLIDE;
        break;
    case 6:
        revSound = self->enabled ? SOUND_EFFECT_BANK6_VEHICLE_ENGINE_REV_PLAYER
                                 : SOUND_EFFECT_BANK6_VEHICLE_ENGINE_REV_RIVAL;
        idleSound = SOUND_EFFECT_BANK6_VEHICLE_ENGINE_IDLE;
        slideSound = SOUND_EFFECT_BANK6_VEHICLE_SLIDE;
        break;
    default:
        return;
    }
    StartVehicleSound(self, revSound, &self->engineRevSound);
    StartVehicleSound(self, idleSound, &self->engineIdleSound);
    StartVehicleSound(self, slideSound, &self->slideSound);
    self->slidePitchOffset = self->engineRevPitchOffset = self->engineIdlePitchOffset = self->unusedPitchOffset =
        RandomFloatInRange(-0.1f, 0.1f);
}

// Finds its parts and its driver and starts the sounds of its engine and tires. For the tally contest it also
// listens for the computers that break, and starts both counts from 0.
void StartVehicle(Vehicle* self)
{
    BaseObject* tallyColliders[16];
    StartPlacedObject(self);
    ResolveObjectLinks(self, ARRAY_COUNT(g_vehicleLinks), g_vehicleLinks);
    self->targetHeading = GetRotationHeading(self->rot);
    if (self->walkerGraph) {
        self->walker = CreateStateWalker(self->walkerGraph, self, STATE_WALKER_KEY_NONE, 0);
        SetStateWalkerTarget(self->walker, self->kind == VEHICLE_KIND_TALLY ? WALKER_KEY_IDLE : WALKER_KEY_REST);
    }
    StartVehicleSounds(self);
    Agent* partner = (Agent*)FindFirstObjectById(g_currentWorld, OBJECT_SEARCH_UNATTACHED | OBJECT_SEARCH_NEAREST,
                                                 OBJECT_ID_PARTNER, self);
    if (partner) {
        self->partner = partner;
        self->collector.pickupReachObject = partner;
        self->collector.pickupReachRadius = VEHICLE_PICKUP_REACH_RADIUS;
    }
    if (self->kind == VEHICLE_KIND_TALLY) {
        s32 count = GatherObjectsWithId(self->world, OBJECT_SEARCH_UNATTACHED | OBJECT_SEARCH_WORLD,
                                        VEHICLE_TALLY_COLLIDER_ID, NULL, ARRAY_COUNT(tallyColliders), tallyColliders);
        for (s32 i = 0; i < count; i++) {
            tallyColliders[i]->desc->addListener(tallyColliders[i], self);
        }
        // Both captions show counts of their own, from 0.
        g_vanTallyCaption.ownCount = 0;
        g_vanTallyCaption.target = &g_vanTallyCaption.ownCount;
        g_fireSlugTallyCaption.ownCount = 0;
        g_fireSlugTallyCaption.target = &g_fireSlugTallyCaption.ownCount;
    }
    for (s32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        VehicleWheel* wheel = &self->wheels[i];
        wheel->placedPos = wheel->part->pos;
    }
    ResetVehicle(self);
}

// Stores v at length 1 in out. Returns the length it had.
static inline f32 NormalizeInto(Vec4& out, Vec4 v)
{
    u128 len = Vu0::Length(Vu0::Q(v));
    Vu0::Q(out) = Vu0::DivX(Vu0::Q(v), len);
    return Vu0::ToFloat(len);
}

// Turns a body that has not stood upright for a while upright, but not soon after a push.
static inline void TurnVehicleUpright(Vehicle* self, f32 dt)
{
    if (g_gameClock.time - self->uprightTime > g_uprightSteerDelay
        && g_gameClock.time - self->pushedTime > g_pushRecoveryTime) {
        Mat3 upright;
        RotateMatrixUpright(&self->rot, NULL, &upright);
        SteerColliderTowardRotation(self, &upright, g_uprightGains.c, NULL, NULL, dt);
    }
}

// Damps the spin of a vehicle in the air, more strongly the longer ago it was pushed.
static inline void DampVehicleSpin(Vehicle* self, f32 dt)
{
    f32 pushRecovery = (g_gameClock.time - self->pushedTime) / g_pushRecoveryTime;
    f32 damping = g_unitRange.Clamp(g_airSpinDampingCurve.Eval(pushRecovery));
    PaddedQuadratic spinGains;
    StoreScaledQuadword(&spinGains, damping, &g_airSpinDampingGains);
    SteerColliderTowardRotation(self, NULL, NULL, &g_zeroVector, spinGains.c, dt);
}

// The push of a strut's damper and of its spring, per unit of the vehicle's mass, each stronger the further the strut
// is pressed in (0 to 1).
static inline f32 GetSuspensionDamping(f32 closingSpeed, f32 compression)
{
    return closingSpeed
        * (g_suspensionDampingCurve.c[0]
           + compression * (g_suspensionDampingCurve.c[1] + compression * g_suspensionDampingCurve.c[2]))
        * g_suspensionDampingGain;
}

static inline f32 GetSuspensionSpring(f32 depth, f32 compression)
{
    return depth
        * (g_suspensionSpringCurve.c[0]
           + compression * (g_suspensionSpringCurve.c[1] + compression * g_suspensionSpringCurve.c[2]))
        * g_suspensionSpringGain;
}

// Ramps a racing vehicle's acceleration toward the target speed. A nitro may add more than the ramp.
static inline void LimitRaceAcceleration(Vehicle* self, f32 speed, f32 nitroAccel, f32 dt, f32* accel)
{
    f32 rampAccel;
    if (speed < self->targetSpeed) {
        ApproachValueWithRamp(speed, self->targetSpeed, dt, &g_speedRampBelow.ramp, &rampAccel);
        *accel = MinF(MaxF(rampAccel, nitroAccel), *accel);
    } else {
        ApproachValueWithRamp(speed, self->targetSpeed, dt, &g_speedRampAbove.ramp, &rampAccel);
        *accel = MaxF(rampAccel, *accel);
    }
}

// Returns the factor on the grip from a nitro, by the fraction of its boost time that is over, and from a pace above 1.
static inline f32 GetGripScale(Vehicle* self, f32 boostFraction)
{
    f32 scale = g_nitroGripRange.Clamp(g_nitroGripCurve.Eval(boostFraction));
    if (self->pace > 1.0f) {
        scale *= self->pace * self->pace;
    }
    return scale;
}

// Adds the particles that a wheel on the ground throws up in dt, more of them the faster the body moves over the
// ground. motion is the body's velocity at the contact.
static inline void AccrueTrailParticles(VehicleWheel* wheel, const Vec4& motion, f32 dt)
{
    u128 side = Vu0::PartAcross(Vu0::Q(motion), Vu0::Q(wheel->contactNormal));
    f32 groundSpeed = Vu0::ToFpuFloat(Vu0::Length(side));
    wheel->trailParticlesOwed += g_wheelTrailRange.Clamp(g_wheelTrailCurve.Eval(groundSpeed)) * dt;
}

// Runs the vehicle's physics for one step. Each wheel on the ground holds the body up like a sprung strut. The
// weight on the wheels sets the grip, which is spent first on turning and then on the speed.
void StepVehicle(Vehicle* self, f32 dt)
{
    StepCollider(self, dt);
    TurnVehicleUpright(self, dt);
    // The struts: each has a spring and a damper that grow stronger the further it is pressed in
    f32 supportForce = 0.0f;
    u32 i;
    VehicleWheel* wheel;
    for (i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        wheel = &self->wheels[i];
        if (wheel->contactStamp != self->contactStamp) {
            continue;
        }
        Vec4 wheelTop;
        Vec4 wheelRest;
        Vec4 dir;
        Vec4 motion;
        Vec4 force;
        Vec4 torque;
        Vec4 accel;
        Vec4 spin;
        // The strut, from the bottom of the wheel at rest to the bottom of one pressed all the way in
        s32 front = IsFrontWheel(i);
        wheelTop = wheel->strutTop->pos;
        wheelTop.z -= front ? self->frontWheelRadius : self->rearWheelRadius;
        TransformPointBetweenFrames(self, NULL, &wheelTop, &wheelTop);
        wheelRest = wheel->part->initialPos;
        wheelRest.z -= front ? self->frontWheelRadius : self->rearWheelRadius;
        TransformPointBetweenFrames(self, NULL, &wheelRest, &wheelRest);
        Vu0::Q(dir) = Vu0::Sub(Vu0::Q(wheelTop), Vu0::Q(wheelRest));
        f32 strutLength = NormalizeInto(dir, dir);
        ComputeObjectMotionInFrame(self, NULL, &wheel->contactPoint, &motion, NULL, NULL, NULL);
        AccrueTrailParticles(wheel, motion, dt);
        // How far the strut is pressed in, 0 to 1
        f32 compressionRaw = Vu0::ToFloat(Vu0::Dot(Vu0::Sub(Vu0::Q(wheel->contactPoint), Vu0::Q(wheelRest)),
                                                   Vu0::Q(dir))) / strutLength;
        f32 compression = ClampBetween(compressionRaw, 0.0f, 1.0f);
        f32 closingSpeed = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Sub(Vu0::Q(wheel->groundVelocity), Vu0::Q(motion)),
                                                    Vu0::Q(dir)));
        f32 depth = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Sub(Vu0::Q(wheel->contactPoint), Vu0::Q(wheelRest)), Vu0::Q(dir)));
        f32 push = GetSuspensionDamping(closingSpeed, compression) + GetSuspensionSpring(depth, compression);
        if (push < 0.0f) {
            continue;
        }
        push *= self->mass;
        Vu0::Q(force) = Vu0::MulX(Vu0::Q(dir), Vu0::Scalar(push));
        Vu0::Q(torque) = Vu0::Cross(Vu0::Sub(Vu0::Q(wheel->contactPoint), Vu0::Q(self->worldPos)), Vu0::Q(force));
        Vu0::Set(accel, Vu0::DivX(Vu0::Q(force), Vu0::Scalar(self->mass)));
        ApplyColliderInverseInertia(self, &torque, &spin);
        AddColliderForce(self, &accel);
        AddColliderTorque(self, &spin);
        supportForce += Vu0::ToFloat(Vu0::Dot(Vu0::Q(force), Vu0::Q(self->rot.r[2])));
    }
    if (supportForce == 0.0f) {
        DampVehicleSpin(self, dt);
    }
    self->wheelLoad = ClampBetween(supportForce / (self->mass * g_fullWheelLoad), 0.0f, 1.0f);
    f32 grip = self->activeZone ? self->activeZone->grip : self->grip;
    // A nitro raises the grip for g_nitroBoostTime
    f32 boostFraction = (g_gameClock.time - self->nitroTime) / g_nitroBoostTime;
    f32 gripLimit = MinF(g_gripLimitCap, grip * supportForce / self->mass);
    gripLimit *= GetGripScale(self, boostFraction);
    // Its velocity at the end of the step, in its own frame
    Vec4 nextVelocity;
    Vu0::Q(nextVelocity) = Vu0::MulAddX(Vu0::Vec::Of(self->velocity), Vu0::Vec::Of(self->acceleration),
                                        Vu0::Vec::ScalarInGpr(dt)).q;
    Vec4 localVelocity;
    Vu0::Q(localVelocity) = Vu0::RotateTransposed(self->rot, Vu0::Q(nextVelocity));
    // The torque that gives the spin the steering asks for at this speed, as far as the front wheels grip
    f32 wheelbase = self->wheels[VEHICLE_WHEEL_FRONT_RIGHT].part->initialPos.x
        - self->wheels[VEHICLE_WHEEL_REAR_RIGHT].part->initialPos.x;
    f32 steerFactor = ClampBetween(self->targetSpeed / self->maxSpeed, 0.0f, 1.0f);
    steerFactor *= g_unitRange.Clamp(g_steerSpeedCurve.Eval(localVelocity.x / self->maxSpeed));
    // The front wheels' speed to the side; over the wheelbase it is the rate they turn the vehicle at
    f32 frontSideSpeed = MinF(localVelocity.x, g_steerSpeedCap) * self->steerAngle;
    f32 steerRate = steerFactor * self->steerAngle;
    Vec4 localSpin;
    Vu0::Q(localSpin) = Vu0::RotateTransposed(self->rot, Vu0::Q(self->spin));
    f32 torqueArm = self->mass * fabsf(self->wheels[VEHICLE_WHEEL_FRONT_RIGHT].part->initialPos.x)
        / self->inertia.r[2].z;
    Vec4 localTorque;
    localTorque.x = localTorque.y = 0.0f;
    localTorque.z = ClampToMagnitude((frontSideSpeed / wheelbase + steerRate * g_steerRateGain - localSpin.z) / dt,
                                     torqueArm * gripLimit);
    f32 yawGripUsed = localTorque.z / torqueArm;
    Vec4 worldTorque;
    Vu0::Q(worldTorque) = Vu0::Rotate(self->rot, Vu0::Q(localTorque));
    gripLimit -= fabsf(yawGripUsed);
    AddColliderTorque(self, &worldTorque);
    // The velocity it wants: the target speed, less while it faces away from the target heading; or, on a
    // nitro, more than its top speed
    f32 boostedPace = g_nitroSpeedRange.Clamp(g_nitroSpeedCurve.Eval(boostFraction)) * self->pace;
    f32 speedScale = MinF(g_nitroSpeedRange.hi, boostedPace) / self->pace;
    Vec4 heading;
    ComputePolarOffset(&heading, self->targetHeading, 1.0f, 0.0f);
    f32 alignFactor =
        g_headingAlignRange.Limit(g_headingAlignCurve.Eval(Vu0::ToFpuFloat(Vu0::Dot(Vu0::Q(heading),
                                                                                    Vu0::Q(self->rot.r[0])))));
    Vec4 wantedVelocity;
    Mat3 turnThisFrame;
    BuildAxisAngleMatrix(&g_unitZVector, (localSpin.z + localTorque.z * (dt * 0.5f)) * dt, &turnThisFrame);
    f32 speed = speedScale > 1.0f ? speedScale * self->maxSpeed : speedScale * alignFactor * self->targetSpeed;
    Vu0::Q(wantedVelocity) = Vu0::FromFloats(speed, 0.0f, 0.0f);
    Vu0::Q(wantedVelocity) = Vu0::RotateXyz(turnThisFrame, Vu0::Q(wantedVelocity));
    // The acceleration toward it, within the grip that is left or what the nitro adds. In a race the speed
    // is ramped
    f32 nitroAccel = g_nitroAccelRange.Limit(g_nitroAccelCurve.Eval(boostFraction));
    Vec4 delta;
    Vec4 worldAccel;
    Vec4 localAccel;
    Vu0::Q(delta) = Vu0::DivX(Vu0::Sub(Vu0::Vec::Of(wantedVelocity), Vu0::Vec::Of(localVelocity)),
                              Vu0::Vec::ScalarInGpr(dt)).q;
    delta.z = 0.0f;
    ClampVectorLength(&delta, &localAccel, MaxF(gripLimit, nitroAccel));
    if (self->targetSpeed != 0.0f && self->kind == VEHICLE_KIND_RACE) {
        LimitRaceAcceleration(self, localVelocity.x, nitroAccel, dt, &localAccel.x);
    }
    Vu0::V(worldAccel) = Vu0::Rotate(self->rot, Vu0::Vec::Of(localAccel));
    AddColliderForce(self, &worldAccel);
    // The wheels throw up particles, the more the further its velocity is from the one it wants
    for (i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        wheel = &self->wheels[i];
        if (wheel->contactStamp == self->contactStamp) {
            wheel->spinParticlesOwed +=
                g_wheelSpinRange.Limit(g_wheelSpinCurve.Eval(Vu0::ToFloat(Vu0::Length(Vu0::Q(delta))) * dt))
                * g_gameClock.dt;
        }
    }
    // The force acts below the center of mass, so it pitches the body
    Vec4 leverTorque;
    Vu0::Q(leverTorque) = Vu0::Cross(Vu0::MulX(Vu0::Q(self->rot.r[2]), Vu0::LoadScalarRef(g_forceLeverDrop)),
                                     Vu0::MulX(Vu0::Q(worldAccel), Vu0::LoadScalarRef(self->mass)));
    ApplyColliderInverseInertia(self, &leverTorque, &worldTorque);
    AddColliderTorque(self, &worldTorque);
}

// Returns the value nearest to x that is outside all the spans, or F32_MAX if there is none.
f32 FindNearestValueOutsideSpans(s32 count, ValueRange* spans, f32 x)
{
    if (!IsInsideAnyRange(count, spans, x)) {
        return x;
    }
    f32 bestDistance = F32_MAX;
    f32 best = F32_MAX;
    for (s32 i = 0; i < count; i++) {
        ValueRange* span = &spans[i];
        f32 distance = fabsf(x - span->lo);
        if (distance < bestDistance && !IsInsideAnyRange(count, spans, span->lo)) {
            best = span->lo;
            bestDistance = distance;
        }
        distance = fabsf(x - span->hi);
        if (distance < bestDistance && !IsInsideAnyRange(count, spans, span->hi)) {
            best = span->hi;
            bestDistance = distance;
        }
    }
    return best;
}

// Every few seconds gives a rival a new pace to ease to: racePace's for its progress in the race, a little more or
// less.
void UpdateVehiclePace(Vehicle* self)
{
    if (self == GetActiveControllable()) {
        return;
    }
    self->pace = ApproachValueWithRamp(self->pace, self->paceTarget, g_gameClock.dt, &g_paceRamp.ramp, NULL);
    if (g_gameClock.time < self->paceChangeTime) {
        return;
    }
    self->paceTarget = self->racePace.range.Limit(self->racePace.curve.Eval(GetRaceProgress(self)));
    self->paceTarget += RandomFloatInRange(-0.05f, 0.05f);
    self->paceChangeTime = g_gameClock.time + g_paceChangeInterval.Random();
}

// Returns how far `to` is past `from` on a loop, the short way around; negative if it is behind.
f32 GetWrappedDifference(f32 loopLength, f32 to, f32 from)
{
    f32 difference = to - from;
    if (difference > 0.5f * loopLength) {
        difference -= loopLength;
    } else if (difference < -0.5f * loopLength) {
        difference += loopLength;
    }
    return difference;
}

// Whether the vehicle is ahead of the other in the race.
s32 IsVehicleAhead(Vehicle* self, Vehicle* other)
{
    s32 lead = self->lap - other->lap;
    if (lead > 0) {
        return 1;
    }
    if (lead < 0) {
        return 0;
    }
    lead = self->currentMarker->index - other->currentMarker->index;
    if (lead > 0) {
        return 1;
    }
    if (lead < 0) {
        return 0;
    }
    return GetWrappedDifference(self->pathLength, self->pathDistance, other->pathDistance) > 0.0f;
}

// Returns the side offset nearest the wanted one that is clear of the spans. When a span lies between the vehicle and
// that offset, returns the near end of the span. When the offset is off the track, returns the wanted one.
// Bug: a vehicle beyond the high end of a span does cross it when the offset nearest the wanted one is its low end.
static inline f32 FindClearSideOffset(Vehicle* self, f32 wanted, s32 spanCount, ValueRange* spans)
{
    f32 best = FindNearestValueOutsideSpans(spanCount, spans, wanted);
    if (!IsInsideRange(&g_sideOffsetRange, best)) {
        best = wanted;
    } else {
        // Stop at the near end of a span that lies between the vehicle and that offset
        for (s32 i = 0; i < spanCount; i++) {
            ValueRange* blocker = &spans[i];
            if (self->sideOffset < best && self->sideOffset < blocker->lo && blocker->lo < best) {
                best = blocker->lo;
            } else if (self->sideOffset > best && self->sideOffset > blocker->hi && blocker->lo > best) {
                best = blocker->hi;
            }
        }
    }
    return best;
}

// Chooses how far to the side of the path the vehicle drives: on the racing line, or as near to it as it can without
// leaving the track or running into a vehicle ahead. Also counts the vehicles ahead of it.
void ChooseVehicleSideOffset(Vehicle* self, s32* aheadCount)
{
    Vehicle* vehicles[16];
    ValueRange spans[16];
    Vec4 pathPoint;
    Vec4 tangent;
    Vec4 sideDir;
    Vec4 rightEnd;
    Vec4 leftEnd;
    Vec4 linePoint;
    // The spans it keeps out of: around each vehicle ahead, the narrower the further away that one is, and off
    // the track on either side
    s32 vehicleCount = GatherObjectsOfClass(self->world, OBJECT_SEARCH_WORLD, CLASS_VEHICLE, NULL,
                                            ARRAY_COUNT(vehicles), vehicles);
    s32 count = 0;
    s32 spanCount = 0;
    for (s32 i = 0; i < vehicleCount; i++) {
        Vehicle* other = vehicles[i];
        if (other == self || other->path != self->path || IsVehicleAhead(self, other)) {
            continue;
        }
        count++;
        f32 distance = WrapModulo(other->pathDistance - self->pathDistance, other->pathLength);
        f32 halfWidth = g_avoidSpanRange.Limit(g_avoidSpanCurve.Eval(distance));
        if (halfWidth <= 0.0f) {
            continue;
        }
        ValueRange* span = &spans[spanCount++];
        span->lo = other->sideOffset - halfWidth;
        span->hi = other->sideOffset + halfWidth;
    }
    *aheadCount = count;
    ValueRange* span = &spans[spanCount++];
    span->lo = -1e6f;
    span->hi = -self->sideLimit;
    span = &spans[spanCount++];
    span->lo = self->sideLimit;
    span->hi = 1e6f;
    // The result is not used
    self->path->curve->vt->timeAtLength(self->path->curve, self->pathDistance + g_pathLookAhead);
    // Where the racing line crosses the track a little ahead
    SAMPLE_CURVE_AT_LENGTH(self->path->curve, self->pathDistance + g_pathLookAhead, &pathPoint, &tangent);
    Vu0::Q(sideDir) = Vu0::Normalize(Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(tangent)));
    Vu0::Q(rightEnd) = Vu0::MulAddX(Vu0::Q(pathPoint), Vu0::Q(sideDir), Vu0::LoadScalar(g_sideOffsetRange.lo));
    Vu0::Q(leftEnd) = Vu0::MulAddX(Vu0::Q(pathPoint), Vu0::Q(sideDir), Vu0::LoadScalar(g_sideOffsetRange.hi));
    FindPathCurvePointNearestSegment(self->racingLine->curve, &rightEnd, &leftEnd, &linePoint, NULL,
                                     &self->racingLineTime, NULL, self->racingLineTime);
    f32 lineOffset = Vu0::ToFpuFloat(Vu0::Dot(Vu0::Sub(Vu0::Q(linePoint), Vu0::Q(pathPoint)), Vu0::Q(sideDir)));
    f32 wanted = ApproachValueWithRamp(self->sideTarget, lineOffset, g_gameClock.dt, &g_sideOffsetRamp, NULL);
    self->sideTarget = FindClearSideOffset(self, wanted, spanCount, spans);
}

// Drives along the path: heads for a point a little ahead at the chosen side offset, as fast as its pace,
// its zone and the bend ahead allow.
void AimVehicleAlongPath(Vehicle* self)
{
    Vec4 pathPoint;
    Vec4 tangent;
    Vec4 side;
    Vec4 toAim;
    if (!self->path) {
        return;
    }
    SAMPLE_CURVE_AT_LENGTH(self->path->curve, self->pathDistance + g_pathLookAhead, &pathPoint, &tangent);
    Vu0::Q(side) = Vu0::Normalize(Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(tangent)));
    Vu0::Q(pathPoint) = Vu0::MulAddX(Vu0::Vec::Of(pathPoint), Vu0::Vec::Of(side),
                                     Vu0::Vec::LoadScalar(self->sideTarget)).q;
    Vu0::Q(toAim) = Vu0::Sub(Vu0::Q(pathPoint), Vu0::Q(self->pos));
    self->targetHeading = ArctangentOfRatio(toAim.y, toAim.x);
    // The path's direction further ahead shows the bend
    Vec4 probeTangent;
    SAMPLE_CURVE_AT_LENGTH(self->path->curve, self->pathDistance + g_pathLookAhead + g_turnProbeLength, NULL,
                           &probeTangent);
    f32 bendAngle = ComputeAngleBetweenVectors(&tangent, &probeTangent, NULL);
    self->targetSpeed = self->pace * self->maxSpeed;
    if (self->activeZone) {
        self->targetSpeed = MinF(self->activeZone->maxSpeed, self->targetSpeed);
    }
    // The speed at which the grip just holds it in the bend: sqrt(radius * grip * gravity)
    if (bendAngle > 0.0f) {
        f32 cornerSpeed = Fpu::Sqrt(g_cornerSpeedFactor[0] * (g_turnProbeLength / bendAngle) * self->grip
                                    * -self->gravity.z);
        if (cornerSpeed < self->targetSpeed) {
            self->targetSpeed = cornerSpeed;
        }
    }
}

// Steers the front wheels toward the target heading, and spins all four at the target speed.
void SteerVehicle(Vehicle* self)
{
    f32 heading = GetRotationHeading(self->rot);
    f32 headingError = WrapAngle(self->targetHeading - heading);
    f32 wantedAngle = ClampToMagnitude(g_steerAngleGain * headingError, g_steerAngleLimit);
    self->steerAngle = ApproachAngleWithRamp(self->steerAngle, wantedAngle, g_gameClock.dt, &g_steerAngleRamp, NULL);
    for (u32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        VehicleWheel* wheel = &self->wheels[i];
        if (IsFrontWheel(i)) {
            wheel->turnRate = self->targetSpeed / self->frontWheelRadius;
        } else {
            wheel->turnRate = self->targetSpeed / self->rearWheelRadius;
        }
    }
}


// A spinning wheel throws up particles only while the vehicle wants to go faster than this.
#define WHEEL_PARTICLE_MIN_SPEED 500.0f
// The sound bank of the levels where they fly low.
#define WHEEL_PARTICLE_LOW_SOUND_BANK 3

// How many of the last places always raise the assist level when a race is lost in them. A better place does so
// only if it had been reached before.
#define RACE_ASSIST_PLACES 3

ValueRange g_wheelParticleRiseRange = { 0.4f, 0.8f };       // the angle they are thrown up at, in radians
ValueRange g_wheelParticleLowRiseRange = { 0.05f, 0.3f };
ValueRange g_wheelParticleSpreadRange = { 0.1f, 0.4f };     // the angle to the outer side
RampProfileHead g_engineSoundSpeedRamp = { 10.0f, 0.0f, 0.1f };
f32 g_engineSoundFullSpeed = 4000.0f;
PaddedQuadratic g_engineIdlePitchCurve = { { -0.5f, 0.7f, 0.0f } };
PaddedQuadratic g_engineIdleVolumeCurve = { { 1.0f, -0.5f, 0.0f } };
ValueRange g_engineIdleVolumeRange = { 0.0f, 1.0f };
PaddedQuadratic g_engineRevPitchCurve = { { -0.5f, 2.0f, 0.0f } };
PaddedQuadratic g_engineRevVolumeCurve = { { 0.5f, 4.0f, 0.0f } };
ValueRange g_engineRevVolumeRange = { 0.0f, 2.0f };
PaddedQuadratic g_engineSoundMixCurve = { { 1.0f, -0.6f, 0.0f } };
ValueRange g_engineSoundMixRange = { 0.25f, 1.0f };
f32 g_engineSoundBoost = 1.1f;
f32 g_tireSlideFullSpeed = 1000.0f;
PaddedQuadratic g_tireSlidePitchCurve = { { 0.5f, 0.25f, 0.0f } };
PaddedQuadratic g_tireSlideVolumeCurve = { { 0.0f, 2.0f, -1.0f } };
ValueRange g_tireSlideVolumeRange = { 0.0f, 1.0f };
PaddedQuadratic g_tireSlideGainCurve = { { 0.0f, 1.0f, 0.0f } };
ValueRange g_tireSlideGainRange = { 0.0f, 1.0f };
f32 g_tireSlideForwardFactor = 0.75f;

// Fades the nitro's effect out with the boost, and takes it out of the world once it is gone.
static inline void FadeNitroEffect(Vehicle* self)
{
    if (self->nitroEffect) {
        f32 boostFraction = (g_gameClock.time - self->nitroTime) / g_nitroBoostTime;
        self->nitroEffect->rateScale = g_unitRange.Limit(g_nitroEffectFadeCurve.Eval(boostFraction));
        if (self->nitroEffect->rateScale == 0.0f) {
            self->nitroEffect->desc->removeFromParent(self->nitroEffect);
        }
    }
}

// Returns the angle about z at which a wheel throws its particles: a random one to the vehicle's outer side, turned
// with the front wheels.
static inline f32 GetWheelThrowHeading(Vehicle* self, s32 wheel)
{
    f32 spread = g_wheelParticleSpreadRange.Random();
    switch (wheel) {
    case VEHICLE_WHEEL_FRONT_RIGHT:
        spread += self->steerAngle;
        break;
    case VEHICLE_WHEEL_FRONT_LEFT:
        spread = self->steerAngle - spread;
        break;
    case VEHICLE_WHEEL_REAR_RIGHT:
        break;
    case VEHICLE_WHEEL_REAR_LEFT:
        spread = -spread;
        break;
    }
    return spread;
}

// Fades the nitro's effect, and spawns the particles the wheels owe: those of a spinning wheel are thrown back from
// its rim, and those of its trail come up where it touches the ground.
void EmitVehicleWheelParticles(Vehicle* self)
{
    FadeNitroEffect(self);
    SpawnFrame spawn;
    for (s32 i = 0; i < ARRAY_COUNT(self->wheels); i++) {
        VehicleWheel* wheel = &self->wheels[i];
        if (wheel->spinParticlesOwed >= 1.0f) {
            if (self->targetSpeed > WHEEL_PARTICLE_MIN_SPEED) {
                Vec4 radiusOffset;
                Vec4 direction;
                Mat3 rotation;
                Mat3 spreadRotation;
                ValueRange* riseRange = g_currentWorld->soundBank == WHEEL_PARTICLE_LOW_SOUND_BANK
                    ? &g_wheelParticleLowRiseRange : &g_wheelParticleRiseRange;
                f32 rise = riseRange->Random();
                BuildAxisAngleMatrix(&g_unitYVector, rise, &rotation);
                f32 spread = GetWheelThrowHeading(self, i);
                BuildAxisAngleMatrix(&g_unitZVector, spread, &spreadRotation);
                rotation = MulRotation(spreadRotation, rotation);
                TransformPointBetweenFrames(NULL, self, &wheel->contactPoint, &spawn.pos);
                // From the point of the rim that moves the way the particle flies
                if (IsFrontWheel(i)) {
                    Vu0::Q(radiusOffset) = Vu0::FromFloats(0.0f, 0.0f, self->frontWheelRadius);
                } else {
                    Vu0::Q(radiusOffset) = Vu0::FromFloats(0.0f, 0.0f, self->rearWheelRadius);
                }
                Vu0::Q(spawn.pos) = Vu0::Sub(Vu0::Add(Vu0::Q(spawn.pos), Vu0::Q(radiusOffset)),
                                             Vu0::Rotate(rotation, Vu0::Q(radiusOffset)));
                TransformDirectionBetweenFrames(NULL, self, &wheel->contactNormal, &direction);
                BuildBasisFromX(&direction, &spawn.rot);
                Vu0::Q(spawn.vel) = Vu0::FromFloats(-self->targetSpeed, 0.0f, 0.0f);
                Vu0::Q(spawn.vel) = Vu0::RotateXyz(rotation, Vu0::Q(spawn.vel));
                ObjectMessage emission;
                emission.flags = SPAWN_MESSAGE_FRAME | SPAWN_MESSAGE_COUNT;
                emission.count = (s32)wheel->spinParticlesOwed;
                emission.frame = &spawn;
                BaseObject* emitter = self->activeZone ? self->activeZone->spinEmitter : self->spinEmitter;
                // Bug: the spin of the frame is not set here, and changes the velocity of what spawns off its center.
                if (emitter) {
                    if (!emitter->parent) {
                        TransformStateToAncestorFrame(self, NULL, &spawn.pos, &spawn.rot, &spawn.vel, NULL);
                    }
                    emitter->desc->receiveMessage(emitter, &emission);
                }
            }
            wheel->spinParticlesOwed -= (s32)wheel->spinParticlesOwed;
        }
        if (wheel->trailParticlesOwed >= 1.0f) {
            Vec4 direction;
            ObjectMessage emission;
            spawn.Clear();
            TransformPointBetweenFrames(NULL, self, &wheel->contactPoint, &spawn.pos);
            TransformDirectionBetweenFrames(NULL, self, &wheel->contactNormal, &direction);
            BuildBasisFromX(&direction, &spawn.rot);
            emission.flags = SPAWN_MESSAGE_FRAME | SPAWN_MESSAGE_COUNT;
            emission.count = (s32)wheel->trailParticlesOwed;
            emission.frame = &spawn;
            BaseObject* emitter = self->activeZone ? self->activeZone->trailEmitter : self->trailEmitter;
            // Bug: for an emitter without a parent the frame is not brought to the world, as it is for a spinning
            // wheel.
            if (emitter) {
                emitter->desc->receiveMessage(emitter, &emission);
            }
            wheel->trailParticlesOwed -= emission.count;
        }
    }
}

void UseNitro(Vehicle* self)
{
    self->nitroTime = g_gameClock.time;
    self->nitros--;
    if (self->nitroEffect) {
        self->nitroEffect->desc->addToParent(self->nitroEffect);
    }
}

// Counts a race the player lost or restarted: records the place he was in, and raises the assist level by how far he
// got. The assist level stays as it is when the place is a good one that he had never reached before.
void RecordLostRace(Vehicle* self)
{
    f32 progress = GetRaceProgress(self);
    // The level's record has a bit for each place reached, counted from the last one
    s32 placeMark = self->placeCount - self->place;
    if (placeMark < RACE_ASSIST_PLACES || IsProgressMarked(g_currentLevel, placeMark)) {
        RaiseAssistForFailure(&g_assistController, progress);
    }
    for (; placeMark >= 0; placeMark--) {
        MarkProgress(g_currentLevel, placeMark);
    }
}

// Ends the vehicle's race. The player wins when no rival finished before, and loses otherwise.
static inline void FinishRace(Vehicle* self)
{
    StateGraph* raceGraph =
        (StateGraph*)FindFirstObjectById(self->world, OBJECT_SEARCH_NEAREST, RACE_GRAPH_ID, self);
    StateWalker* walker = (StateWalker*)raceGraph->walkers.head;
    s32 key;
    GetStateWalkerDestinationKey(walker, &key);
    if (self == GetActiveControllable()) {
        self->lap = self->lapCount;
    }
    switch (key) {
    case RACE_KEY_RACING:
        if (self == GetActiveControllable()) {
            SetStateWalkerTarget(walker, RACE_KEY_WON);
            ResetAssist(&g_assistController);
        } else {
            SetStateWalkerTarget(walker, RACE_KEY_RIVAL_FINISHED);
        }
        break;
    case RACE_KEY_RIVAL_FINISHED:
        if (self == GetActiveControllable()) {
            SetStateWalkerTarget(walker, RACE_KEY_LOST);
            RecordLostRace(self);
        }
        break;
    }
}

// Follows the vehicle past the markers of the track. The lap markers count only in their order, and the end of the
// last lap finishes the race. A zone holds until the vehicle enters another or leaves any. aheadCount is not used.
void UpdateVehicleMarkers(Vehicle* self, s32 aheadCount)
{
    for (s32 i = 0; i < self->markerCount; i++) {
        PathMarker* marker = &self->markers[i];
        s32 inside = IsPointInsideZoneShape(marker->item, &self->pos);
        if (inside == marker->inside) {
            continue;
        }
        marker->inside = inside;
        switch (marker->kind) {
        case PATH_MARKER_KIND_LAP:
            if (inside && marker->previous == self->currentMarker) {
                self->currentMarker = marker;
                if (marker == self->firstMarker) {
                    self->lap++;
                    if (self->lap > self->lapCount) {
                        FinishRace(self);
                    }
                }
            }
            break;
        case PATH_MARKER_KIND_ZONE:
            if (inside) {
                self->activeZone = marker;
            } else {
                self->activeZone = NULL;
            }
            break;
        }
    }
}

// Sets the sound of the engine by how fast the vehicle drives, and that of the tires by how much they slide. With
// weight on the wheels the engine mostly follows the vehicle's own speed; the less they carry, the more it follows the
// speed the vehicle wants.
void UpdateVehicleSound(Vehicle* self, f32 dt)
{
    if (!self->engineIdleSound) {
        return;
    }
    f32 targetFraction = ClampBetween(self->targetSpeed / g_engineSoundFullSpeed, 0.0f, 1.0f);
    self->soundSpeed = ApproachValueWithRamp(self->soundSpeed, targetFraction, dt, &g_engineSoundSpeedRamp, NULL);
    f32 forwardSpeed = Vu0::ToFloat(Vu0::Dot(Vu0::Vec::Of(self->velocity), Vu0::Vec::Of(self->worldRot.r[0])));
    f32 forwardFraction = ClampBetween(forwardSpeed / g_engineSoundFullSpeed, 0.0f, 1.0f);
    f32 mix = g_engineSoundMixRange.Limit(g_engineSoundMixCurve.Eval(self->wheelLoad));
    // From here on mix is the speed the engine sounds at, as a share of g_engineSoundFullSpeed.
    mix = (1.0f - mix) * forwardFraction + mix * g_engineSoundBoost * self->soundSpeed;
    SetSoundPitch(self->engineIdleSound, g_engineIdlePitchCurve.Eval(mix) + self->engineIdlePitchOffset);
    SetSoundVolume(self->engineIdleSound, g_engineIdleVolumeRange.Limit(g_engineIdleVolumeCurve.Eval(mix)));
    SetSoundPitch(self->engineRevSound, g_engineRevPitchCurve.Eval(mix) + self->engineRevPitchOffset);
    SetSoundVolume(self->engineRevSound, g_engineRevVolumeRange.Limit(g_engineRevVolumeCurve.Eval(mix)));
    Vec4 localVelocity;
    Vec4 drift;
    TransformDirectionBetweenFrames(NULL, self, &self->velocity, &localVelocity);
    Vu0::Q(drift) = Vu0::MulAddX(Vu0::Q(localVelocity), Vu0::Q(g_unitXVector),
                                 Vu0::Scalar(-self->targetSpeed));
    drift.x *= g_tireSlideForwardFactor;
    f32 slide = ClampBetween(Vu0::ToFloat(Vu0::LengthXY(Vu0::Q(drift))) / g_tireSlideFullSpeed, 0.0f, 1.0f);
    slide *= g_tireSlideGainRange.Limit(g_tireSlideGainCurve.Eval(self->wheelLoad));
    SetSoundPitch(self->slideSound, g_tireSlidePitchCurve.Eval(slide) + self->slidePitchOffset);
    SetSoundVolume(self->slideSound, g_tireSlideVolumeRange.Limit(g_tireSlideVolumeCurve.Eval(slide)));
}


// What a vehicle does to a body it runs into: the velocity it gives it, in its own frame, the
// share of its own velocity it adds, and the spin per unit of that velocity. Then the speed above which
// a floor grips the vehicle fully (ComputeVehicleContactMaterial).
Vec4 g_vehiclePushVelocity = { 2000.0f, 0.0f, 2000.0f, 0.0f };
f32 g_vehiclePushVelocityShare = 0.5f;
f32 g_vehiclePushSpinScale = 0.002f;
f32 g_vehicleGripMinSpeed = 800.0f;
// Eases a wheel that has left the ground back to its rest position.
RampProfile g_wheelReturnRamp = { 2000.0f, 0.0f, 0.15f, 0.0f };

// Knocks away the bodies the vehicle's bumper touches, and gives the contacts back to the world. The first
// VEHICLE_PUSHED_CAPACITY are remembered and not pushed again until the next attack. A pushed vehicle notes the time,
// a pushed guard is hurt.
void PushVehicleContacts(Vehicle* self)
{
    if (!self->ramContacts) {
        return;
    }
    for (BodyContact* contact = self->ramContacts; contact; contact = contact->next) {
        s32 otherEnd = 1 - GetContactEndOf(contact, self);
        Collider* other = contact->end[otherEnd].body;
        s32 i;
        // Skip a body it has pushed already.
        for (i = 0; i < self->pushedCount; i++) {
            if (other == self->pushed[i]) {
                break;
            }
        }
        if (i < self->pushedCount) {
            continue;
        }
        // Push it forward and up from the vehicle, and spin it over in that direction.
        Vec4 push;
        Vec4 spin;
        TransformDirectionBetweenFrames(self, NULL, &g_vehiclePushVelocity, &push);
        Vu0::Q(push) = Vu0::MulAddX(Vu0::Q(push), Vu0::Q(self->velocity),
                                    Vu0::LoadScalar(g_vehiclePushVelocityShare));
        Vu0::Set(spin, Vu0::MulX(Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(push)),
                                 Vu0::LoadScalar(g_vehiclePushSpinScale)));
        other->descriptor()->setVelocity(other, &push);
        other->descriptor()->setSpin(other, &spin);
        if (self->pushedCount < ARRAY_COUNT(self->pushed)) {
            self->pushed[self->pushedCount++] = other;
        }
        if (IsObjectOfKind(other, CLASS_VEHICLE)) {
            ((Vehicle*)other)->pushedTime = g_gameClock.time;
        } else if (IsObjectOfKind(other, CLASS_AGENT)) {
            ChangeAgentState((Agent*)other, AGENT_STATE_HURT, NULL);
        }
    }
    FreePooledContactChain(self->world, self->ramContacts);
    self->ramContacts = NULL;
}

// Updates the vehicle each frame: its speed and heading by its mode, then its sound, steering,
// wheels, markers and contacts.
void UpdateVehicle(Vehicle* self, f32 dt)
{
    s32 aheadCount = 0;
    UpdateControllable(self, dt);
    switch (self->mode) {
    case VEHICLE_MODE_IDLE:
        self->targetSpeed = 0;
        break;
    case VEHICLE_MODE_PATH:
        UpdateVehiclePace(self);
        ChooseVehicleSideOffset(self, &aheadCount);
        AimVehicleAlongPath(self);
        break;
    case VEHICLE_MODE_PAD:
        break;
    }
    UpdateVehicleSound(self, dt);
    SteerVehicle(self);
    EmitVehicleWheelParticles(self);
    UpdateVehicleMarkers(self, aheadCount);
    PushVehicleContacts(self);
    // Upright: its up axis within 60 degrees of the vertical.
    if (self->rot.r[2].z > 0.5f) {
        self->uprightTime = g_gameClock.time;
    }
    if (self->mode != VEHICLE_MODE_IDLE) {
        ResetRootRestFrames(self);
    }
}

// Returns the state graph of the level's race or tally contest, or null.
static inline StateGraph* FindRaceGraph(Vehicle* self)
{
    return (StateGraph*)FindFirstObjectById(self->world, OBJECT_SEARCH_WORLD, RACE_GRAPH_ID, NULL);
}

// What Square does, by the kind of vehicle.
static inline void DoVehicleSquareAction(Vehicle* self)
{
    switch (self->kind) {
    case VEHICLE_KIND_RACE:
        // A nitro, or a refusal sound with none left or too soon after the last.
        if (self->nitros > 0 && g_gameClock.time - self->nitroTime > g_nitroCooldown) {
            UseNitro(self);
            StartSoundEffect(SOUND_EFFECT_NITRO_BOOST, NULL, NULL, NULL, 0.0f, 0.0f, 2.0f, -0.25f, 0.0f, NULL, NULL);
        } else {
            PlaySoundEffect(SOUND_EFFECT_TOCK);
        }
        break;
    case VEHICLE_KIND_TALLY:
        // Its attack; it may push every body again.
        if (self->walkerGraph) {
            SetStateWalkerTarget(self->walker, WALKER_KEY_ATTACK);
            self->pushedCount = 0;
        }
        break;
    case VEHICLE_KIND_PLAIN:
        break;
    }
}

// Counts the player's place in the race from the vehicles ahead.
static inline void UpdateRacePlace(Vehicle* self)
{
    Vehicle* vehicles[16];
    s32 vehicleCount = GatherObjectsOfClass(self->world, OBJECT_SEARCH_WORLD, CLASS_VEHICLE,
                                            NULL, ARRAY_COUNT(vehicles), vehicles);
    s32 place = 1;
    for (s32 i = 0; i < vehicleCount; i++) {
        if (self != vehicles[i] && IsVehicleAhead(vehicles[i], self)) {
            place++;
        }
    }
    if (place != self->place || vehicleCount != self->placeCount) {
        self->place = place;
        self->placeCount = vehicleCount;
        self->placeChangeTime = g_gameClock.time;
    }
}

// While the race is on, keeps the player's place, which changes at most twice a second.
static inline void UpdatePlaceInRace(Vehicle* self)
{
    StateGraph* graph = FindRaceGraph(self);
    if (!graph) {
        return;
    }
    s32 key;
    GetStateWalkerDestinationKey((StateWalker*)graph->walkers.head, &key);
    switch (key) {
    case RACE_KEY_RACING:
    case RACE_KEY_RIVAL_FINISHED:
        if (g_gameClock.time - self->placeChangeTime > 0.5f && self->path) {
            UpdateRacePlace(self);
        }
        break;
    }
}

// Decides a tally contest: won when the player's tally reaches the goal, lost when the others' does, which raises the
// assist level.
static inline void UpdateTallyContest(Vehicle* self)
{
    StateGraph* graph = FindRaceGraph(self);
    if (!graph) {
        return;
    }
    StateWalker* walker = (StateWalker*)graph->walkers.head;
    s32 key;
    GetStateWalkerDestinationKey(walker, &key);
    if (key != RACE_KEY_RACING) {
        return;
    }
    if (g_vanTallyCaption.ownCount >= g_vehicleTallyGoal) {
        SetStateWalkerTarget(walker, RACE_KEY_WON);
    } else if (g_fireSlugTallyCaption.ownCount >= g_vehicleTallyGoal) {
        SetStateWalkerTarget(walker, RACE_KEY_LOST);
        RaiseAssistForFailure(&g_assistController, 1.0f);
    }
}

// Controls the vehicle the player is in: its heading, and in VEHICLE_MODE_PAD its speed and
// what Square does; then the state of its contest, a race or a tally contest.
void ControlVehicle(Vehicle* self, PadRecord* pad, f32 dt)
{
    // The heading: toward the stick, or kept as it is; in VEHICLE_MODE_PATH the path sets it.
    if (self->mode != VEHICLE_MODE_PATH) {
        if (pad->leftStick.magnitude > 0.0f) {
            ComputeCameraRelativeStickHeading(g_camera, pad, CAMERA_RELATIVE_STICK_LEFT, &self->targetHeading);
        } else {
            self->targetHeading = GetRotationHeading(self->rot);
        }
    }
    // Driven by the pad: the speed from the stick, cut in a tampered copy of the game, and Square for
    // the kind's action.
    if (self->mode == VEHICLE_MODE_PAD) {
        self->targetSpeed = self->maxSpeed * pad->leftStick.magnitude;
        if (g_movieChecksumFailed) {
            self->targetSpeed *= 0.4f;
        }
        if (pad->pressed & PAD_BUTTON_SQUARE) {
            ClearPadPressedBits(pad, PAD_BUTTON_SQUARE);
            DoVehicleSquareAction(self);
        }
    }
    HandleStepSequenceSkipButtons(self, pad);
    // A zone limits the speed.
    if (self->activeZone) {
        self->targetSpeed = MinF(self->activeZone->maxSpeed, self->targetSpeed);
    }
    switch (self->kind) {
    case VEHICLE_KIND_RACE:
        UpdatePlaceInRace(self);
        break;
    case VEHICLE_KIND_TALLY:
        UpdateTallyContest(self);
        break;
    case VEHICLE_KIND_PLAIN:
        break;
    }
}

// Shows the captions of the vehicle's contest, while no menu or fade is up: the nitros, lap and
// place of a race that is on, or the two tallies.
void UpdateVehicleScreenElements(Vehicle* self)
{
    s32 showRace = 0;
    s32 showTally = 0;
    switch (self->kind) {
    case VEHICLE_KIND_RACE: {
        StateGraph* graph = FindRaceGraph(self);
        if (graph) {
            s32 key;
            GetStateWalkerDestinationKey((StateWalker*)graph->walkers.head, &key);
            switch (key) {
            case RACE_KEY_RACING:
            case RACE_KEY_RIVAL_FINISHED:
                showRace = AreMenusAndFadeClear();
                break;
            }
        }
        break;
    }
    case VEHICLE_KIND_TALLY:
        showTally = AreMenusAndFadeClear();
        break;
    }
    if (showRace) {
        g_nitroCountCaption.vt->show(&g_nitroCountCaption);
        g_raceLapCaption.vt->show(&g_raceLapCaption);
        g_racePlaceCaption.vt->show(&g_racePlaceCaption);
    } else {
        g_nitroCountCaption.vt->hide(&g_nitroCountCaption);
        g_raceLapCaption.vt->hide(&g_raceLapCaption);
        g_racePlaceCaption.vt->hide(&g_racePlaceCaption);
    }
    if (showTally) {
        g_vanTallyCaption.vt->show(&g_vanTallyCaption);
        g_fireSlugTallyCaption.vt->show(&g_fireSlugTallyCaption);
    } else {
        g_vanTallyCaption.vt->hide(&g_vanTallyCaption);
        g_fireSlugTallyCaption.vt->hide(&g_fireSlugTallyCaption);
    }
}

// Ends a contact pass for the wheels: those stamped during it touch the ground from now on, and older contacts no
// longer count.
void ReleaseVehicleContacts(Vehicle* self)
{
    self->contactStamp++;
}

// Whether a lies below b along axis (their dot products with it).
static inline s32 IsLowerAlong(const Vec4& a, const Vec4& b, const Vec4& axis)
{
    return Vu0::ToFloat(Vu0::Dot(Vu0::Q(a), Vu0::Q(axis))) < Vu0::ToFloat(Vu0::Dot(Vu0::Q(b), Vu0::Q(axis)));
}

// Notes where a wheel touches the ground and how the ground moves there, unless the contact pass already found a higher
// point.
static inline void KeepWheelContact(Vehicle* self, VehicleWheel* wheel, Collider* other, const ColliderSpan& hit)
{
    if (wheel->contactStamp != self->contactStamp + 1
        || IsLowerAlong(wheel->contactPoint, hit.point[0], self->rot.r[2])) {
        wheel->contactStamp = self->contactStamp + 1;
        wheel->contactPoint = hit.point[0];
        wheel->contactNormal = hit.normal[0];
        ComputeObjectMotionInFrame(other, NULL, &wheel->contactPoint, &wheel->groundVelocity, NULL,
                                   NULL, NULL);
    }
}

// What driving over an object does: an explosive is set off, and a contact breakable that accepts the vehicle breaks.
static inline void DriveOverObject(Vehicle* self, Collider* other)
{
    if (other->id == OBJECT_ID_LEVEL) {
        return;
    }
    if (other->desc->flags & CLASS_FLAG_EXPLOSIVE) {
        if (((Explosive*)other)->contactMode == EXPLOSIVE_CONTACT_ANY) {
            StartExplosiveCountdown((Explosive*)other, 0.0f);
        }
    } else if (IsObjectOfKind(other, CLASS_CONTACT_BREAKABLE)
               && !((ContactBreakable*)other)->breakPending && CanObjectBreak((Breakable*)other, self)) {
        TouchContactBreakable((ContactBreakable*)other, self);
    }
}

// Collides the vehicle with another collider. On ground (what is fixed, or breaks when struck), each wheel
// sweeps a segment down its suspension, from its start point to its rest position at the bottom of the wheel,
// and keeps its highest hit of the contact pass. Anything else meets the bumper.
void CollideVehicleWithObject(Vehicle* self, Collider* other, s32 nodeCount, FaceTreeNode* nodes, FaceTreeNode* cut)
{
    if (other->treeLocked || (other->desc->flags & CLASS_FLAG_STRIKE_BREAKABLE)) {
        for (u32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
            VehicleWheel* wheel = &self->wheels[i];
            s32 frontPair = IsFrontWheel(i);
            Vec4 from;
            Vec4 to;
            Vec4 radiusSplat;
            ColliderSpan hit;
            from = wheel->strutTop->pos;
            from.z -= frontPair ? self->frontWheelRadius : self->rearWheelRadius;
            TransformPointBetweenFrames(self, NULL, &from, &from);
            to = wheel->part->initialPos;
            to.z -= frontPair ? self->frontWheelRadius : self->rearWheelRadius;
            TransformPointBetweenFrames(self, NULL, &to, &to);
            // Draw the start back, away from the end, by the radius.
            u128* fromQuad = &Vu0::Q(from);
            u128 start = *fromQuad;
            f32 radius = frontPair ? self->frontWheelRadius : self->rearWheelRadius;
            u128 back = Vu0::Sub(Vu0::Q(from), Vu0::Q(to));
            Vu0::Q(radiusSplat) = Vu0::FromFloat(radius);
            *fromQuad = Vu0::MulAddX(start, Vu0::Normalize(back), Vu0::Q(radiusSplat));
            if (CollectColliderSpansInCut(other, cut, &from, &to, 1, &hit) > 0 && hit.time[0] > 0.0f) {
                KeepWheelContact(self, wheel, other, hit);
                DriveOverObject(self, other);
            }
        }
    } else if (self->bumper && IsObjectAttached(self->bumper)) {
        // Anything else meets the bumper: a sphere against its mesh, or mesh against mesh.
        if (other->isSphere) {
            Collider* mesh = self->bumper;
            AddSphereMeshContacts(other, other->sphereRadius, &other->worldPos, mesh, mesh->tree.count,
                            mesh->tree.nodes, NULL, &self->ramContacts);
        } else if (nodes) {
            AddMeshMeshContacts(self->bumper, other, nodeCount, nodes, cut, &self->ramContacts);
        }
    }
}

// Sets the friction and bounce of one of the vehicle's contacts. Against something locked in place
// it slides, but a floor (its normal within 45 degrees of up) grips fully while it moves fast.
void ComputeVehicleContactMaterial(Vehicle* self, BodyContact* contact, s32 end)
{
    if (!contact->end[1 - end].body->lockedToBody) {
        contact->friction = 0.15f;
        contact->bounce = 0.5f;
    } else if (contact->normal.z * g_contactSideSigns[end] > FLOOR_MIN_NORMAL_Z
               && Vu0::ToFloat(Vu0::Length(Vu0::Vec::Of(self->velocity))) > g_vehicleGripMinSpeed) {
        contact->friction = 1.0f;
        contact->bounce = 0.15f;
    } else {
        contact->friction = contact->bounce = 0.0f;
    }
}

// Updates the model's bones, then places the wheels: each on the ground it touches, or eased back to
// its rest position, turned by its roll and, in front, by the steering.
void UpdateVehicleBoneMatrices(Vehicle* self, FadedTransform* transform)
{
    UpdateModelBoneMatrices(self, transform);
    for (u32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        VehicleWheel* wheel = &self->wheels[i];
        Mat3 rotation;
        Mat3 tilt;
        Mat3 turn;
        wheel->turnAngle += wheel->turnRate * g_gameClock.dt;
        if (wheel->contactStamp == self->contactStamp) {
            TransformPointBetweenFrames(NULL, self, &wheel->contactPoint, &wheel->placedPos);
            wheel->placedPos.z += IsFrontWheel(i) ? self->frontWheelRadius : self->rearWheelRadius;
        } else {
            Vu0::Q(wheel->placedPos) = ApproachPointWithRamp(Vu0::Q(wheel->placedPos),
                                                             Vu0::Q(wheel->part->initialPos), g_gameClock.dt,
                                                             &g_wheelReturnRamp.ramp, NULL);
        }
        if (IsFrontWheel(i)) {
            BuildAxisAngleMatrix(&g_unitZVector, self->steerAngle, &tilt);
        } else {
            tilt = g_identityMatrix;
        }
        BuildAxisAngleMatrix(&g_unitYVector, wheel->turnAngle, &turn);
        rotation = MulRotation(tilt, turn);
        if (wheel->suspensionBone) {
            Vec4 bonePos;
            TransformPointBetweenFrames(wheel->part->parent, wheel->suspensionBone->parent, &wheel->placedPos,
                                        &bonePos);
            wheel->suspensionBone->descriptor()->setPosition(wheel->suspensionBone, &bonePos);
        }
        wheel->part->descriptor()->setPosition(wheel->part, &wheel->placedPos);
        wheel->part->descriptor()->setRotation(wheel->part, &rotation);
    }
}

// Draws the vehicle, then its shadow, kept upright, and the axles as beams between its front and its
// rear wheels.
void DrawVehicle(Vehicle* self, Camera* camera, FadedTransform* transform)
{
    DrawCollider(self, camera, transform);
    // The shadow: upright, stretched as the vehicle is.
    if (self->shadow) {
        f32 axisLength[3];
        FadedTransform shadowTransform;
        Vec4 pos;
        Mat3 rot;
        for (s32 i = 0; i < 3; i++) {
            Vu0::StoreX(axisLength[i], Vu0::Length(Vu0::Q(self->worldRot.r[i])));
        }
        BuildPlacedObjectTransform(self, transform, &shadowTransform);
        RotateMatrixUpright(&self->worldRot, NULL, &rot);
        f32 scaleX = MaxF(axisLength[2], axisLength[0]);
        f32 scaleY = MaxF(axisLength[2], axisLength[1]);
        Vu0::Q(rot.r[0]) = Vu0::MulX(Vu0::Q(rot.r[0]), Vu0::Scalar(scaleX));
        Vu0::Q(rot.r[1]) = Vu0::MulX(Vu0::Q(rot.r[1]), Vu0::Scalar(scaleY));
        Vu0::Q(pos) = Vu0::Add(Vu0::Q(self->worldPos), Vu0::Rotate(rot, Vu0::Q(self->shadow->pos)));
        BuildMatrixFromRotationAndTranslation(&pos, &rot, &shadowTransform.matrix);
        self->shadow->descriptor()->queueModelParts(self->shadow, camera, &shadowTransform);
    }
    if (self->frontAxle || self->rearAxle) {
        Vec4 wheelPoints[VEHICLE_WHEEL_COUNT];
        for (s32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
            TransformPointBetweenFrames(self, NULL, &self->wheels[i].placedPos, &wheelPoints[i]);
        }
        if (self->frontAxle) {
            DrawBeamBetweenPoints(self->frontAxle, camera, &wheelPoints[VEHICLE_WHEEL_FRONT_RIGHT],
                                  &wheelPoints[VEHICLE_WHEEL_FRONT_LEFT], 1.0f,
                                  transform ? transform->outerFade : 1.0f);
        }
        if (self->rearAxle) {
            DrawBeamBetweenPoints(self->rearAxle, camera, &wheelPoints[VEHICLE_WHEEL_REAR_RIGHT],
                                  &wheelPoints[VEHICLE_WHEEL_REAR_LEFT], 1.0f,
                                  transform ? transform->outerFade : 1.0f);
        }
    }
}

// Grows the collider's bounds to hold the wheels at their rest positions.
void UpdateVehicleBounds(Vehicle* self)
{
    UpdateColliderBounds(self);
    for (u32 i = 0; i < VEHICLE_WHEEL_COUNT; i++) {
        VehicleWheel* wheel = &self->wheels[i];
        if (wheel->part) {
            Vec4 center = wheel->part->initialPos;
            TransformPointBetweenFrames(self, NULL, &center, &center);
            ExpandColliderBoundsBySphere(self, &center,
                                         IsFrontWheel(i) ? self->frontWheelRadius : self->rearWheelRadius);
        }
    }
}

// Starts a key scene; the partner, the driver, plays it in the vehicle's place when it has one.
void StartVehicleKeyScene(Vehicle* self, s32 mode, PlacedObject* other)
{
    if (self->partner) {
        SetAgentPatrolClip(self->partner, NULL);
        self->partner->descriptor()->startKeyScene(self->partner, mode, other);
    } else {
        StartControllableKeyScene(self, mode, other);
    }
}

// Finds where the vehicle is on its path: the nearest path time, the distance along the path there
// and how far to the side of it the vehicle is.
void LocateVehicleOnPath(Vehicle* self)
{
    if (!self->path) {
        return;
    }
    Vec4 nearest;
    Vec4 tangent;
    Vec4 side;
    FIND_NEAREST_CURVE_POINT_NEAR_TIME(self->path->curve, &self->pos, self->pathTime, NULL, &nearest, &tangent,
                                       &self->pathTime, NULL);
    Vu0::Q(side) = Vu0::Normalize(Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(tangent)));
    self->pathDistance = self->path->curve->vt->lengthAtTime(self->path->curve, self->pathTime);
    Vu0::StoreX(self->sideOffset, Vu0::Dot(Vu0::Sub(Vu0::Q(self->pos), Vu0::Q(nearest)), Vu0::Q(side)));
}

// Recomputes the collider's frame, then the vehicle's position on its path.
void RecomputeVehicleFrame(Vehicle* self)
{
    RecomputeColliderFrame(self);
    LocateVehicleOnPath(self);
}

// Captures the collider's pose, as the base collider does.
void CaptureVehiclePose(Vehicle* self, f32 dt, ColliderPose* pose)
{
    CaptureColliderPose(self, dt, pose);
}

// When the player gets into the vehicle, points the race captions at its nitros, lap and place. When he leaves it while
// driving, it goes idle.
void HandleVehicleActivation(Vehicle* self, s32 active)
{
    HandleControllableActivation(self, active);
    if (active) {
        g_nitroCountCaption.target = &self->nitros;
        g_raceLapCaption.target = &self->lap;
        g_raceLapCaption.limit = &self->lapCount;
        g_racePlaceCaption.target = &self->place;
        g_racePlaceCaption.limit = &self->placeCount;
        SetWorldHudOwner(self->world, self);
    } else if (self->mode == VEHICLE_MODE_PAD) {
        SetVehicleMode(self, VEHICLE_MODE_IDLE);
    }
}

// Scores a computer that breaks: for the van when this vehicle broke it, else for the fire slugs. Both tallies stop
// when either reaches the goal.
void HandleVehicleNotification(Vehicle* self, s32 kind, void* arg)
{
    HandleControllableNotification(self, kind, arg);
    if (kind == OBJECT_NOTIFY_BROKEN) {
        ContactBreakable* broken = (ContactBreakable*)arg;
        if (broken->id == VEHICLE_TALLY_COLLIDER_ID && g_vanTallyCaption.ownCount < g_vehicleTallyGoal
            && g_fireSlugTallyCaption.ownCount < g_vehicleTallyGoal) {
            if (broken->toucher->root == self) {
                g_vanTallyCaption.ownCount++;
            } else {
                g_fireSlugTallyCaption.ownCount++;
            }
        }
    }
}

// Finds the distance along the vehicle's path of a lap marker, whose shape is item.
static inline void LocateLapMarker(Vehicle* self, PathMarker* marker, ZoneShape* item)
{
    Vec4 markerPos;
    GetObjectWorldPosition(item, &markerPos);
    FIND_NEAREST_CURVE_POINT(self->path->curve, &markerPos, NULL, NULL, NULL, NULL, &marker->pathLength);
}

// Gives the vehicle a path, and finds its own place and that of every lap marker on it.
void SetVehiclePath(Vehicle* self, PathCurveObject* path)
{
    self->path = path;
    FIND_NEAREST_CURVE_POINT(path->curve, &self->pos, NULL, NULL, NULL, &self->pathTime, NULL);
    LocateVehicleOnPath(self);
    self->sideTarget = self->sideOffset;
    self->pathLength = self->path->curve->vt->endLength(self->path->curve);
    for (s32 i = 0; i < self->markerCount; i++) {
        PathMarker* marker = &self->markers[i];
        if (marker->kind == PATH_MARKER_KIND_LAP) {
            LocateLapMarker(self, marker, marker->item);
        }
    }
}

// Gives the vehicle its racing line, and finds its place on it.
void SetVehicleRacingLine(Vehicle* self, PathCurveObject* path)
{
    Vec4 nearest;
    self->racingLine = path;
    FIND_NEAREST_CURVE_POINT(path->curve, &self->pos, NULL, &nearest, NULL, &self->racingLineTime, NULL);
}

// Adds an object as a lap marker, in the ring of markers the vehicle passes in order.
void AddVehicleLapMarker(Vehicle* self, ZoneShape* item)
{
    if (!item || self->markerCount >= ARRAY_COUNT(self->markers)) {
        return;
    }
    PathMarker* marker = &self->markers[self->markerCount++];
    marker->item = item;
    marker->kind = PATH_MARKER_KIND_LAP;
    // Link it into the ring as the last marker, passed just before the first.
    if (!self->firstMarker) {
        self->currentMarker = marker;
        self->firstMarker = marker;
        marker->previous = marker;
    } else {
        marker->previous = self->firstMarker->previous;
        self->firstMarker->previous = marker;
        marker->index = marker->previous->index + 1;
    }
    // Its distance along the path.
    if (self->path) {
        LocateLapMarker(self, marker, item);
    }
}

// Adds a zone to the vehicle's markers: ground with its own grip, top speed and wheel particles.
void AddVehicleZoneMarker(Vehicle* self, ZoneShape* item, f32 grip, f32 maxSpeed, BaseObject* spinEmitter,
                          BaseObject* trailEmitter)
{
    if (!item || self->markerCount >= ARRAY_COUNT(self->markers)) {
        return;
    }
    PathMarker* marker = &self->markers[self->markerCount++];
    marker->item = item;
    marker->kind = PATH_MARKER_KIND_ZONE;
    marker->grip = grip;
    marker->maxSpeed = maxSpeed;
    marker->spinEmitter = spinEmitter;
    marker->trailEmitter = trailEmitter;
}

// Changes the vehicle's mode; VEHICLE_MODE_PAD also puts the player in it.
void SetVehicleMode(Vehicle* self, s32 mode)
{
    if (mode == self->mode) {
        return;
    }
    self->mode = mode;
    self->modeStartTime = g_gameClock.time;
    if (mode == VEHICLE_MODE_PAD && self != GetActiveControllable()) {
        ActivateControllable(self);
    }
}

// A weight as a vector, for AddWeightedVectors.
static inline Quadword MakeWeight(f32 weight)
{
    Quadword result;
    StoreFloatAsQuadword((u128*)&result, weight);
    return result;
}

// The coefficients of a quadratic as a vector.
static inline Quadword LoadQuadratic(const PaddedQuadratic& curve)
{
    Quadword result;
    CopyQuadword((u128*)&result, &curve);
    return result;
}

// Sets a quadratic to the weighted sum of two others.
static inline void BlendQuadratics(PaddedQuadratic& out, f32 firstWeight, const PaddedQuadratic& first,
                                   f32 secondWeight, const PaddedQuadratic& second)
{
    StoreQuadword((u128*)&out, AddWeightedVectors(MakeWeight(firstWeight), LoadQuadratic(first),
                                                  MakeWeight(secondWeight), LoadQuadratic(second)));
}

// Sets the vehicle's laps, nitros and pace back for the start of a race, the pace by the level's assist level. It does
// not move the vehicle.
void ResetVehicle(Vehicle* self)
{
    self->lap = 1;
    self->currentMarker = self->firstMarker;
    self->nitros = 0;
    self->nitroTime = -10.0f;
    self->paceChangeTime = -10.0f;
    self->pushedTime = -10.0f;
    self->placeChangeTime = -10.0f;
    // The race's pace: the hard and the easy one blended by the level's assist level.
    f32 easyWeight = g_unitRange.Limit(self->assistCurve.Eval(g_currentLevel->assistLevel));
    f32 hardWeight = 1.0f - easyWeight;
    BlendQuadratics(self->racePace.curve, hardWeight, self->basePaces.hard.curve, easyWeight,
                    self->basePaces.easy.curve);
    self->racePace.range.Blend(hardWeight, self->basePaces.hard.range, easyWeight, self->basePaces.easy.range);
    f32 pace = self->racePace.range.Limit(self->racePace.curve.c[0]);
    self->paceTarget = pace;
    self->pace = pace;
}

// The sum of two vectors, each scaled by the x of its weight.
Quadword AddWeightedVectors(Quadword firstWeight, Quadword first, Quadword secondWeight, Quadword second)
{
    return Vu0::MulXSum(first, firstWeight, second, secondWeight);
}
