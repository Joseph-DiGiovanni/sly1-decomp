// SPDX-License-Identifier: CC0-1.0
// The follow camera (FollowCameraController): the third-person camera that tracks its target, turned by the right
// stick and by the target's motion, on the rail of its camera zone if it has one.
#include "common.h"
#include "math/heading_direction.h"
#include "physics/mesh_hit_entry.h"
#include "system/game_clock.h"
#include "player/player_state.h"
#include "camera/camera_zone.h"
#include "camera/follow_camera.h"
#include "physics/collider.h"
#include "camera/camera_controller.h"
#include "camera/camera.h"
#include "player/player.h"
#include "ui/screen_element.h"
#include "ui/warp_page.h"
#include "vu0.h"
#include "fpu.h"
#include "system/pad_record.h"
#include "math/ramp_profile.h"
#include "math/value_range.h"
#include "audio/sound_effect.h"
#include "audio/sound_effect_id.h"
#include "system/heap.h"
#include "system/pad_input.h"
#include "objects/placed_object.h"
#include "math/math_helpers.h"
#include "math/vector_math.h"
#include "objects/path_curve.h"
#include "world/world.h"
#include "math/math_constants.h"
#include "world/global_tables.h"
#include "libm.h"
#include "math/scalar_math.h"
#include "math/normalize.h"

// The seconds a zone's return drift waits: after the player last turned the camera, and after the camera started or
// snapped or the target was last busy.
#define FOLLOW_CAMERA_RETURN_TURN_DELAY 10.0f
#define FOLLOW_CAMERA_RETURN_DELAY 0.75f

// The points of the target the follow camera looks for (g_followCameraProbeOffsets).
#define FOLLOW_CAMERA_PROBE_COUNT 5

// The spring that takes the look point to the one the player's state chooses.
#define FOLLOW_CAMERA_LOOK_STIFFNESS 8.0f
#define FOLLOW_CAMERA_LOOK_DAMPING -6.0f

// The lead's length on the ground from which the camera drifts at full speed, and the same while Sly sneaks; then the
// weight of the drift in his own zone.
#define FOLLOW_CAMERA_DRIFT_LEAD 600.0f
#define FOLLOW_CAMERA_SNEAK_DRIFT_LEAD 200.0f
#define FOLLOW_CAMERA_OWN_ZONE_WEIGHT 3.0f

// The search for a free place (FindFreeFollowCameraPlace): how far from the target a free point to look from may be,
// and the angle between two tries. A try's score, the lower the better, is
// (VIEW_COST - free share of the way) * (angle + ANGLE_BIAS).
#define FOLLOW_CAMERA_FREE_POINT_RADIUS 500.0f
#define FOLLOW_CAMERA_SEARCH_STEP (PI / 11.0f)
#define FOLLOW_CAMERA_SEARCH_VIEW_COST 1.25f
#define FOLLOW_CAMERA_SEARCH_ANGLE_BIAS (27.0f * RADIANS_PER_DEGREE)

// The seconds since the target was last in sight before it is looked for again, and before the camera snaps.
f32 g_followCameraSightCheckDelay = 0.5f;
f32 g_followCameraOutOfSightDelay = 2.0f;
s32 g_followCameraPushDisabled = 0;
// The settings of a new zone, and of the follow camera without one: 450 back and 125 up from the target.
FollowCameraSettings g_cameraZoneSettingsDefaults = {
    -450.0f, { 0 },
    { { { 0, 1.0f, 0 } }, { { 0, 1.0f, 0 } }, { { 125.0f, 1.0f, 0 } } },
    { { -F32_MAX, F32_MAX }, { -F32_MAX, F32_MAX }, { -F32_MAX, F32_MAX } },
    0, -0.1f,
    1.0f, 1.0f, 1.0f, { 0 },
    1.0f, 1.0f, 1.0f, { 0 },
    1.0f, 1.0f, { 0 }
};
PaddedQuadratic g_cameraZoneLeadCurveDefault = { { 0.0f, 0.5f, 0.0f } };
ValueRange g_cameraZoneLeadRangeDefault = { 0, F32_MAX };
// The fastest the camera swings with the target's motion, before turnScale and the boost below, and turns by the
// stick, in radians a second.
f32 g_followCameraTurnLimit = 2.5f;
f32 g_followCameraStickTurnSpeed = 2.5f;
f32 g_followCameraStickTurnAcceleration = 15.0f;
// The swing is faster while the left stick points sideways and back: up to 1.5 times, at 30 degrees below level.
PaddedQuadratic g_followCameraTurnBoostCurve = { { 1.0f, -2.0f, -2.0f } };
ValueRange g_followCameraTurnBoostRange = { 1.0f, 2.0f };
RampProfile g_followCameraDriftRamp = { 0.5f, 0.0f, 0.5f, 0.0f };
// The swing's share by the seconds since the player last turned the camera.
PaddedQuadratic g_followCameraTurnResumeCurve = { { 0.0f, 1.0f, 0.0f } };
RampProfile g_followCameraTurnScaleRamp = { 4.0f, 0.0f, 0.25f, 0.0f };
RampProfile g_followCameraRecenterRamp = { 2.5f, 0.0f, 0.35f, 15.0f };
// The points of the target, seen from the camera, that the camera looks for: one is enough.
Vec4 g_followCameraProbeOffsets[] = {
    { 0, 0, 0, 0 },
    { 0, -50.0f, 0, 0 },
    { 0, 50.0f, 0, 0 },
    { 0, 0, 75.0f, 0 },
    { 0, 0, -50.0f, 0 },
};

// Starts the follow camera on a zone, or on none, from where the camera is now, unless the zone snaps it into
// place. The zone's field of view, if it has one, takes over.
void ActivateFollowCameraController(FollowCameraController* self, CameraZone* zone)
{
    CameraTargetPose targetPose;
    Vec4 blended;
    Vec4 localPoint;
    Vec4 lookPoint;
    Vec4 offset;
    Camera* cam = self->owner;
    self->justActivated = 1;
    self->zone = zone;
    Collider* target = cam->controllers[0].target;
    FollowCameraSettings* settings = GetCameraZoneSettings(zone);
    GetCameraTargetPose(cam, target, &targetPose, 0.0f);
    BlendFollowCameraLookPoint(settings, &targetPose, &blended, NULL);
    // The look point depends on the rail position, which is found from the look point off the rail
    if (zone) {
        if (zone->curve) {
            TransformPointBetweenFrames(NULL, zone, &blended, &localPoint);
            FIND_NEAREST_CURVE_POINT(zone->curve, &localPoint, NULL, NULL, NULL, NULL, &zone->railPosition);
        } else if (zone->hasCircularRail != 0) {
            UpdateCameraZoneRailPosition(self, &targetPose);
        }
        BlendFollowCameraLookPoint(settings, &targetPose, &blended, zone);
    }
    // The near plane, not the eye, is what keeps clear of the geometry
    Vu0::Q(lookPoint) = Vu0::Add(Vu0::Q(blended), Vu0::Q(g_camera->lookOffset));
    ConvertOffsetToCylindrical(&cam->position, &lookPoint, &self->angle, &self->distance, &self->height);
    f32 reach = Fpu::Sqrt(self->distance * self->distance + self->height * self->height);
    f32 scale = (reach - cam->nearDistance) / reach;
    self->distance *= scale;
    self->height *= scale;
    ComputePolarOffset(&offset, self->angle, self->distance, self->height);
    Vu0::Q(self->placedPosition) = Vu0::Add(Vu0::Q(lookPoint), Vu0::Q(offset));
    self->mode = FOLLOW_CAMERA_MODE_NONE;
    if (zone && zone->snapsCamera != 0) {
        SnapCamera(cam, NULL);
    }
    self->lastSeenTime = g_gameClock.time;
    self->returnDelayStart = g_gameClock.time;
    self->lastTurnTime = g_gameClock.time - FOLLOW_CAMERA_RETURN_TURN_DELAY;
    self->enterDriftDone = 0;
    if (zone && zone->fieldOfViewOverride != 0.0f) {
        zone->savedFieldOfView = g_camera->fieldOfViewGoal;
        g_camera->fieldOfViewGoal = zone->fieldOfViewOverride;
    }
    SetCameraAimOffsetFromScreenPoint(cam, &lookPoint, settings->screenOffsetX, settings->screenOffsetY);
}

// Leaves the zone, and restores the field of view it overrode.
void DeactivateFollowCameraController(FollowCameraController* self, void* arg)
{
    CameraZone* zone = self->zone;
    if (zone && zone->fieldOfViewOverride != 0.0f) {
        g_camera->fieldOfViewGoal = zone->savedFieldOfView;
    }
    self->zone = NULL;
}

// The follow camera starts only when it is activated.
void HandleFollowCameraControllerPushed(FollowCameraController* self, void* arg)
{
}

// The follow camera ends when it is deactivated.
void HandleFollowCameraControllerRemoved(FollowCameraController* self, void* arg)
{
}

// Moves the zone's rail position along with the target: the nearest length along a curve, searched for near
// the last one, or the arc length round a circle.
void UpdateCameraZoneRailPosition(FollowCameraController* self, CameraTargetPose* targetPose)
{
    Vec4 blended;
    Vec4 localPoint;
    CameraZone* zone = self->zone;
    if (!zone || (!zone->curve && !zone->hasCircularRail)) {
        return;
    }
    BlendFollowCameraLookPoint(GetCameraZoneSettings(zone), targetPose, &blended, NULL);
    TransformPointBetweenFrames(NULL, zone, &blended, &localPoint);
    if (zone->curve) {
        FIND_NEAREST_CURVE_POINT_NEAR_LENGTH(zone->curve, &localPoint, zone->railPosition, NULL, NULL, NULL, NULL,
                                             &zone->railPosition);
    } else {
        f32 angle = GetHeadingBetween(zone->railCenter, localPoint);
        if (angle < 0.0f) {
            angle += TWO_PI;
        }
        zone->railPosition = angle * zone->railRadius;
    }
}

// How fast the camera drifts along with a lead: in proportion to the lead's length on the ground, up to 1.
static inline f32 ComputeDriftSpeed(const Vec4* lead, f32 scale)
{
    return MinF(1.0f, Vu0::ToFloat(Vu0::LengthXY(Vu0::Q(*lead))) * scale);
}

// Whether the camera has just swung onto one of the rail's two angles: it crossed it since the last update, or
// sits on it, and is not on the far side of the circle.
#define FOLLOW_CAMERA_HAS_REACHED_SIDE(lastAngle, lastSideAngle, angle, sideAngle)           \
    ((WrapAngle((lastAngle) - (lastSideAngle)) * WrapAngle((angle) - (sideAngle)) <= 0.0f || \
      fabsf(WrapAngle((angle) - (sideAngle))) < 0.0001f) &&                                  \
     fabsf(WrapAngle((angle) - (sideAngle))) < HALF_PI)

// Sets the mode, and off the rail the angle, for a snap: behind the target, on the rail if there is one, or at the
// angle the snap was given. The angles of the rail's sides are only read for the sides in allowedModes.
static inline void SnapFollowCameraMode(FollowCameraController* self, const Camera* cam, CameraTargetPose* targetPose,
                                        s32 allowedModes, const f32* forwardAngle, const f32* backwardAngle)
{
    if (cam->hasSnapAngle != 0) {
        self->mode = FOLLOW_CAMERA_MODE_FREE;
        self->angle = cam->snapAngle;
    } else if (!(allowedModes & FOLLOW_CAMERA_MODE_RAIL)) {
        self->mode = FOLLOW_CAMERA_MODE_FREE;
        self->angle = targetPose->pose.heading;
    } else if (!(allowedModes & FOLLOW_CAMERA_MODE_BACKWARD)) {
        self->mode = FOLLOW_CAMERA_MODE_FORWARD;
    } else if (allowedModes & FOLLOW_CAMERA_MODE_FORWARD) {
        f32 forwardTurn = WrapAngle(*forwardAngle - targetPose->pose.heading);
        f32 backwardTurn = WrapAngle(*backwardAngle - targetPose->pose.heading);
        if (fabsf(forwardTurn) < fabsf(backwardTurn)) {
            self->mode = FOLLOW_CAMERA_MODE_FORWARD;
        } else {
            self->mode = FOLLOW_CAMERA_MODE_BACKWARD;
        }
    } else {
        self->mode = FOLLOW_CAMERA_MODE_BACKWARD;
    }
}

// Computes the lead, the vector the camera swings and drifts with: the target's velocity or, when the zone has a
// lookAtObject, the direction to that object, with the length the zone's lead curve gives for the distance.
static inline void ComputeFollowCameraLead(CameraZone* zone, CameraTargetPose* targetPose, Vec4* lead)
{
    if (zone && zone->lookAtObject) {
        Vec4 toObject;
        Vu0::Q(toObject) = Vu0::Sub(Vu0::Q(zone->lookAtObject->worldPos), Vu0::Q(targetPose->pose.position));
        toObject.z = 0.0f;
        f32 distance = NormalizeVector(toObject, g_zeroVector);
        f32 leadLength = zone->leadRange.Limit(zone->leadCurve.Eval(distance));
        Vu0::Set(*lead, Vu0::MulX(Vu0::Q(toObject), Vu0::Scalar(leadLength)));
    } else {
        *lead = targetPose->pose.velocity;
    }
}

// Turns the camera by the right stick: at a speed that goes with the square of the push, reached with a limited
// acceleration. Returns the new angle.
static inline f32 TurnFollowCameraByStick(FollowCameraController* self, const PadRecord* pad, f32 dt)
{
    f32 maxChange = g_followCameraStickTurnAcceleration * dt;
    f32 wanted = pad->rightStick.x * fabsf(pad->rightStick.x) * g_followCameraStickTurnSpeed;
    self->angleVelocity = ClampBetween(wanted, self->angleVelocity - maxChange, self->angleVelocity + maxChange);
    return WrapAngle(self->angle + self->angleVelocity * dt);
}

// Returns the speed at which the camera drifts back to the zone's rail. It starts once two delays are over, one since
// the player last turned the camera and one since returnDelayStart, and rises over the zone's ramp time.
static inline f32 GetReturnDriftSpeed(const FollowCameraController* self, const CameraZone* zone)
{
    f32 sinceDelay = g_gameClock.time - (self->returnDelayStart + FOLLOW_CAMERA_RETURN_DELAY);
    f32 sinceTurnDelay = g_gameClock.time - (self->lastTurnTime + FOLLOW_CAMERA_RETURN_TURN_DELAY);
    f32 rampTime = zone->returnDriftRampTime;
    f32 share = 0.0f;
    if (rampTime > 0.0f) {
        share = ClampToRange(&g_unitRange, sinceDelay / rampTime)
              * ClampToRange(&g_unitRange, sinceTurnDelay / zone->returnDriftRampTime);
    } else if (sinceDelay > 0.0f && sinceTurnDelay > 0.0f) {
        share = 1.0f;
    }
    return share * zone->returnDriftSpeed;
}

// Returns the speed at which the camera drifts to the zone's rail after entering the zone.
static inline f32 GetEnterDriftSpeed(const CameraZone* zone)
{
    f32 share;
    if (zone->enterDriftRampTime > 0.0f) {
        share = ClampToRange(&g_unitRange, (g_gameClock.time - zone->stateChangeTime) / zone->enterDriftRampTime);
    } else {
        share = 1.0f;
    }
    return share * zone->enterDriftSpeed;
}

// Returns the velocity that the spring gives the camera's distance or height dt seconds later.
static inline f32 GetFollowCameraSpringVelocity(const FollowCameraSettings* settings, f32 velocity, f32 value, f32 goal,
                                                f32 dt)
{
    return (settings->springDamping * g_cameraAimSpringDamping * dt + 1.0f) * velocity
         + (goal - value) * settings->springStiffness * g_cameraAimSpringStiffness * dt;
}

// Springs the look offset toward the look point that the player's state chooses, when it chooses one.
static inline void SpringLookPointOffset(const Collider* target, const Vec4* blended, f32 dt)
{
    if (target == g_player && g_player->cameraSpringMode == CAMERA_SPRING_LOOK_POINT) {
        Vec4 goal;
        Vu0::Q(goal) = Vu0::Sub(Vu0::Q(g_player->cameraLookPoint), Vu0::Q(*blended));
        SpringCameraVector(g_camera, &g_camera->lookOffset, &g_camera->lookVelocity, &goal,
                           FOLLOW_CAMERA_LOOK_STIFFNESS, FOLLOW_CAMERA_LOOK_DAMPING, dt);
    }
}

// For a zone with the cylindrical frame, turns a place in the rail's frame into its angle, distance and height. The
// angle holds at last frame's, and follows the real one only to stay within the zone's lag limit of it.
static inline void ApplyCylindricalFrame(FollowCameraController* self, CameraZone* zone, Vec4* railPlace)
{
    if (zone->usesCylindricalFrame != 0) {
        ConvertOffsetToCylindrical(railPlace, &g_zeroVector, &railPlace->x, &railPlace->y, &railPlace->z);
        if (self->justActivated == 0) {
            railPlace->x += ClampToMagnitude(WrapAngle(self->frameAngle - railPlace->x), zone->frameAngleLagLimit);
        }
        self->frameAngle = railPlace->x;
    }
}

// Starts turning the camera round behind the target, for a push of the stick's button.
static inline void StartRecentering(FollowCameraController* self, PadRecord* pad, const CameraTargetPose* targetPose)
{
    ClearPadPressedBits(pad, PAD_BUTTON_R3);
    PlaySoundEffect(SOUND_EFFECT_CAMERA_TURN);
    self->recentering = 1;
    self->recenterAngle = WrapAngle(targetPose->pose.heading);
    self->lastTurnTime = g_gameClock.time;
    self->enterDriftDone = 1;
}

// Gets the direction the left stick points in, right without a push.
static inline void GetLeftStickDirection(const PadRecord* pad, Vec4* out)
{
    Vu0::V(*out) = Vu0::Vec::Of(Vu0::FromFloats(pad->leftStick.x, pad->leftStick.y, 0.0f));
    Vu0::Set(*out, Vu0::NormalizeOr(Vu0::Vec::Of(*out), Vu0::Vec::Of(g_unitXVector)));
}

// Gets the direction whose part of the lead swings the camera: across the view or along it, as the zone or else the
// pose has it.
static inline void GetFollowCameraTurnAxis(const CameraZone* zone, const CameraTargetPose* targetPose,
                                           const Vec4* toLookPoint, Vec4* axis)
{
    s32 turnAxis =
        (zone && zone->turnAxisOverride != CAMERA_TURN_AXIS_FROM_POSE) ? zone->turnAxisOverride : targetPose->pose.turnAxis;
    switch (turnAxis) {
    case CAMERA_TURN_AXIS_ACROSS:
        Vu0::Q(*axis) = Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(*toLookPoint));
        break;
    case CAMERA_TURN_AXIS_ALONG:
        *axis = *toLookPoint;
        break;
    }
}

// Returns the camera's angle after a drift toward goal at a share of the full speed (speed), or freeAngle, the angle
// after the swing alone, when that is nearer to goal.
static inline f32 DriftFollowCamera(f32 angle, f32 goal, f32 freeAngle, f32 speed, f32 dt)
{
    RampProfileHead driftRamp;
    driftRamp.Set(g_followCameraDriftRamp.ramp.maxSpeed * speed, g_followCameraDriftRamp.ramp.endSpeed * speed,
                  g_followCameraDriftRamp.ramp.rampTime);
    f32 driftAngle = ApproachAngleWithRamp(angle, WrapAngle(angle + WrapAngle(goal - angle)), dt,
                                           &driftRamp, NULL);
    f32 driftMiss = fabsf(WrapAngle(goal - driftAngle));
    if (fabsf(WrapAngle(goal - freeAngle)) < driftMiss) {
        driftAngle = freeAngle;
    }
    return driftAngle;
}

// Gets the direction the target faces on the ground. A rolling Sly spins, so he faces where he moves.
static inline void GetTargetFacing(const Collider* target, Vec4* out)
{
    Mat3 unusedBasis;
    if (target == g_player && g_player->state == PLAYER_STATE_ROLL) {
        *out = target->velocity;
    } else {
        *out = target->worldRot.r[0];
    }
    FlattenDirection(*out, g_unitXVector);
}

// Puts the eye behind the near plane, which stands at offset from the look point.
static inline void PlaceEyeBehindNearPlane(const Camera* cam, const Vec4& lookPoint, const Vec4& offset, Vec4* eye)
{
    f32 length = Vu0::ToFpuFloat(Vu0::Length(Vu0::Q(offset)));
    Vu0::Q(*eye) = Vu0::Add(Vu0::Q(lookPoint), Vu0::MulX(Vu0::Q(offset), Vu0::Scalar((length + cam->nearDistance) / length)));
}

// Returns the share of its full speed at which the camera drifts: it grows with the lead, sooner while Sly sneaks. 0
// without him.
static inline f32 GetGaitDriftSpeed(const Vec4* lead)
{
    if (g_player) {
        if (g_player->state == PLAYER_STATE_CONTEXT && g_player->contextMode == PLAYER_CONTEXT_MODE_SNEAK) {
            return ComputeDriftSpeed(lead, 1.0f / FOLLOW_CAMERA_SNEAK_DRIFT_LEAD);
        }
        return ComputeDriftSpeed(lead, 1.0f / FOLLOW_CAMERA_DRIFT_LEAD);
    }
    return 0.0f;
}

// Moves the camera's distance and height on toward their goals by their springs.
static inline void SpringFollowCameraPlace(FollowCameraController* self, const FollowCameraSettings* settings, f32* distance,
                                           f32* height, f32 dt)
{
    self->distanceVelocity = GetFollowCameraSpringVelocity(settings, self->distanceVelocity, self->distance,
                                                           *distance, dt);
    *distance = self->distance + self->distanceVelocity * dt;
    self->heightVelocity = GetFollowCameraSpringVelocity(settings, self->heightVelocity, self->height, *height, dt);
    *height = self->height + self->heightVelocity * dt;
}

// Sets the mode the frame starts with: free when the camera was just activated, the snap's for a snap, and free when
// the zone does not allow the side it is on. The angles are as in SnapFollowCameraMode.
static inline void SettleFollowCameraMode(FollowCameraController* self, const Camera* cam, CameraTargetPose* targetPose,
                                          s32 allowedModes, const f32* forwardAngle, const f32* backwardAngle)
{
    if (self->justActivated != 0) {
        self->mode = FOLLOW_CAMERA_MODE_FREE;
    }
    if (cam->snapping != 0) {
        SnapFollowCameraMode(self, cam, targetPose, allowedModes, forwardAngle, backwardAngle);
        self->returnDelayStart = g_gameClock.time;
        self->lastTurnTime = g_gameClock.time - FOLLOW_CAMERA_RETURN_TURN_DELAY;
    }
    if (!(self->mode & allowedModes) && self->mode > FOLLOW_CAMERA_MODE_NONE && self->mode < FOLLOW_CAMERA_MODE_RAIL) {
        self->mode = FOLLOW_CAMERA_MODE_FREE;
    }
}

// Returns how fast the camera swings with the lead's part along axis: less just after the player turned the camera, and
// more while the left stick points sideways and back.
static inline f32 ComputeSwingRate(const FollowCameraController* self, const Vec4* lead, const Vec4* axis, f32 lookDistance,
                                   const Vec4* stick)
{
    f32 rate = ClampToMagnitude(Vu0::ToFloat(Vu0::Dot(Vu0::Q(*lead), Vu0::Q(*axis))) / lookDistance,
                                g_followCameraTurnLimit) * self->turnScale;
    rate *= g_followCameraTurnBoostRange.Limit(g_followCameraTurnBoostCurve.Eval(stick->y));
    rate *= g_unitRange.Limit(g_followCameraTurnResumeCurve.Eval(g_gameClock.time - self->lastTurnTime));
    return rate;
}

// Per-frame update of the follow camera. It stays behind or ahead of the target along the zone's rail, or
// swings round it with its motion. The right stick turns it by hand and the stick's button turns it round behind
// the target; left alone, it drifts back to the rail.
void UpdateFollowCameraController(FollowCameraController* self, CameraTargetPose* targetPose, PadRecord* pad, f32 dt)
{
    // The player turns the camera in real time, whatever the game's speed, or in game time while the map screen is open
    f32 step = (g_warpMenu.open != 0) ? g_gameClock.dt : g_gameClock.step;
    Camera* cam = self->owner;
    CameraZone* zone = self->zone;
    Collider* target = cam->controllers[0].target;
    s32 allowedModes;
    s32 enterDriftEnabled;
    s32 returnDriftEnabled;
    if (zone) {
        allowedModes = zone->allowedModes;
        enterDriftEnabled = zone->enterDriftEnabled;
        returnDriftEnabled = zone->returnDriftEnabled;
    } else {
        allowedModes = FOLLOW_CAMERA_MODE_FREE;
        enterDriftEnabled = returnDriftEnabled = 0;
    }
    UpdateCameraZoneRailPosition(self, targetPose);
    FollowCameraSettings* settings = GetCameraZoneSettings(zone);
    Vec4 blended;
    Vec4 lookPoint;
    BlendFollowCameraLookPoint(settings, targetPose, &blended, zone);
    SpringLookPointOffset(target, &blended, dt);
    Vu0::Q(lookPoint) = Vu0::Add(Vu0::Q(blended), Vu0::Q(g_camera->lookOffset));
    self->turnScale = ApproachValueWithRamp(
        self->turnScale, (targetPose->pose.flags & COLLIDER_POSE_FLAG_NO_CAMERA_TURN) ? 0.0f : settings->turnRate, dt,
        &g_followCameraTurnScaleRamp.ramp, NULL);
    self->returnDelayStart = MaxF(targetPose->pose.lastBusyTime, self->returnDelayStart);
    Vec4 railPlace;
    Vec4 railDirection;
    Vec4 forwardPlace;
    Vec4 backwardPlace;
    f32 forwardAngle, forwardDistance, forwardHeight;
    f32 backwardAngle, backwardDistance, backwardHeight;
    // The rail's places for the camera, around the look point: one behind the target as it goes forward along
    // the rail and one as it comes back
    if (zone && (allowedModes & FOLLOW_CAMERA_MODE_RAIL)) {
        ComputeCameraZoneRailCoordinates(zone, &blended, &railPlace, &railDirection);
        ApplyCylindricalFrame(self, zone, &railPlace);
        if (allowedModes & FOLLOW_CAMERA_MODE_FORWARD) {
            PlaceFollowCameraOnRail(zone->railPosition, zone->cameraSettings.distance, zone, &railPlace,
                                    zone->cameraSettings.placementCurves, zone->cameraSettings.placementRanges,
                                    FOLLOW_CAMERA_MODE_FORWARD, &forwardPlace);
            ConvertOffsetToCylindrical(&forwardPlace, &lookPoint, &forwardAngle, &forwardDistance, &forwardHeight);
        }
        if (zone->allowedModes & FOLLOW_CAMERA_MODE_BACKWARD) {
            PlaceFollowCameraOnRail(zone->railPosition, zone->cameraSettings.distance, zone, &railPlace,
                                    zone->cameraSettings.placementCurves, zone->cameraSettings.placementRanges,
                                    FOLLOW_CAMERA_MODE_BACKWARD, &backwardPlace);
            ConvertOffsetToCylindrical(&backwardPlace, &lookPoint, &backwardAngle, &backwardDistance, &backwardHeight);
        }
    }
    SettleFollowCameraMode(self, cam, targetPose, allowedModes, &forwardAngle, &backwardAngle);
    Vec4 lead;
    ComputeFollowCameraLead(zone, targetPose, &lead);
    f32 angle = self->angle;
    if ((pad->pressed & PAD_BUTTON_R3) && (allowedModes & FOLLOW_CAMERA_MODE_FREE)) {
        StartRecentering(self, pad, targetPose);
    } else if (!(pad->pressed & PAD_BUTTON_R3) && (allowedModes & FOLLOW_CAMERA_MODE_FREE)
               && (pad->rightStick.magnitude > 0.0f || self->angleVelocity != 0.0f || self->recentering != 0)) {
        if (self->mode != FOLLOW_CAMERA_MODE_FREE) {
            PlaySoundEffect(SOUND_EFFECT_CAMERA_TURN);
        }
        if (pad->rightStick.magnitude > 0.0f) {
            self->recentering = 0;
        }
        if (self->recentering != 0) {
            angle = ApproachAngleLimitingAcceleration(self->angle, self->angleVelocity, self->recenterAngle, step,
                                                  &g_followCameraRecenterRamp, &self->angleVelocity);
            if (angle == self->recenterAngle) {
                self->recentering = 0;
            }
        } else {
            angle = TurnFollowCameraByStick(self, pad, step);
        }
        self->mode = FOLLOW_CAMERA_MODE_FREE;
        self->lastTurnTime = g_gameClock.time;
        self->enterDriftDone = 1;
    } else if (self->mode == FOLLOW_CAMERA_MODE_FREE) {
        // Swing with the lead's part across the view, or along it
        Vec4 stick;
        GetLeftStickDirection(pad, &stick);
        Vec4 toLookPoint;
        Vu0::Q(toLookPoint) = Vu0::Sub(Vu0::Q(lookPoint), Vu0::Q(cam->position));
        toLookPoint.z = 0.0f;
        f32 lookDistance = NormalizeVector(toLookPoint, g_unitXVector);
        Vec4 axis;
        GetFollowCameraTurnAxis(zone, targetPose, &toLookPoint, &axis);
        f32 freeAngle = WrapAngle(angle + ComputeSwingRate(self, &lead, &axis, lookDistance, &stick) * dt);
        if (!(allowedModes & FOLLOW_CAMERA_MODE_RAIL)) {
            angle = freeAngle;
        } else {
            // Which of the rail's places to drift to, and how much of the turn is that drift
            f32 weight;
            f32 goal;
            if (!zone->curve && zone->hasCircularRail == 0) {
                weight = 1.0f;
                goal = forwardAngle;
            } else if (target == g_player && zone == g_player->ownCameraZone) {
                weight = FOLLOW_CAMERA_OWN_ZONE_WEIGHT;
                goal = forwardAngle;
            } else if (self->mode == FOLLOW_CAMERA_MODE_FORWARD) {
                // Never taken, nor is the next one: the mode is free here
                weight = 1.0f;
                goal = forwardAngle;
            } else if (self->mode == FOLLOW_CAMERA_MODE_BACKWARD) {
                weight = 1.0f;
                goal = backwardAngle;
            } else {
                // The more the target faces along the rail, the stronger
                Vec4 forward;
                GetTargetFacing(target, &forward);
                TransformDirectionBetweenFrames(zone, NULL, &railDirection, &railDirection);
                f32 facing = Vu0::ToFloat(Vu0::Dot(Vu0::Q(forward), Vu0::Q(railDirection)));
                weight = facing * facing * (3.0f - fabsf(facing));
                if (!(allowedModes & FOLLOW_CAMERA_MODE_BACKWARD)) {
                    goal = forwardAngle;
                } else {
                    goal = facing > 0.0f ? forwardAngle : backwardAngle;
                }
            }
            // The zone's drifts keep the camera moving while Sly stands
            f32 speed = GetGaitDriftSpeed(&lead);
            speed *= settings->followSpeed;
            if (returnDriftEnabled != 0) {
                f32 returnDriftSpeed = GetReturnDriftSpeed(self, zone);
                if (speed * weight < returnDriftSpeed) {
                    weight = 1.0f;
                    speed = returnDriftSpeed;
                }
            }
            if (enterDriftEnabled != 0 && self->enterDriftDone == 0) {
                f32 enterDriftSpeed = GetEnterDriftSpeed(zone);
                if (speed * weight < enterDriftSpeed) {
                    weight = 1.0f;
                    speed = enterDriftSpeed;
                }
            }
            // Blend the drift with the swing. Once the camera reaches one of the rail's places it stays there
            f32 driftAngle = DriftFollowCamera(angle, goal, freeAngle, speed, dt);
            angle = WrapAngle(angle + (1.0f - weight) * WrapAngle(freeAngle - angle) + weight * WrapAngle(driftAngle - angle));
            if (self->justActivated == 0) {
                if ((allowedModes & FOLLOW_CAMERA_MODE_FORWARD)
                    && FOLLOW_CAMERA_HAS_REACHED_SIDE(self->angle, self->lastForwardAngle, angle, forwardAngle)) {
                    self->mode = FOLLOW_CAMERA_MODE_FORWARD;
                    self->enterDriftDone = 1;
                } else if ((allowedModes & FOLLOW_CAMERA_MODE_BACKWARD)
                    && FOLLOW_CAMERA_HAS_REACHED_SIDE(self->angle, self->lastBackwardAngle, angle, backwardAngle)) {
                    self->mode = FOLLOW_CAMERA_MODE_BACKWARD;
                    self->enterDriftDone = 1;
                }
            }
        }
    }
    f32 placeAngle, placeDistance, placeHeight;
    f32 screenX;
    f32 screenY;
    // Where the camera goes and where on the screen it keeps the look point; between the rail's two places,
    // a blend of both
    switch (self->mode) {
    case FOLLOW_CAMERA_MODE_FORWARD:
        placeAngle = forwardAngle;
        placeDistance = forwardDistance;
        placeHeight = forwardHeight;
        screenX = settings->screenOffsetX;
        screenY = settings->screenOffsetY;
        break;
    case FOLLOW_CAMERA_MODE_BACKWARD:
        placeAngle = backwardAngle;
        placeDistance = backwardDistance;
        placeHeight = backwardHeight;
        screenX = -settings->screenOffsetX;
        screenY = settings->screenOffsetY;
        break;
    case FOLLOW_CAMERA_MODE_FREE:
        placeAngle = angle;
        if (!(allowedModes & FOLLOW_CAMERA_MODE_RAIL)) {
            placeDistance = fabsf(settings->distance);
            placeHeight = settings->placementCurves[2].c[0];
            screenX = settings->screenOffsetX;
            screenY = settings->screenOffsetY;
        } else {
            f32 blend;
            if (!(allowedModes & FOLLOW_CAMERA_MODE_BACKWARD)) {
                blend = 1.0f;
            } else if ((allowedModes & FOLLOW_CAMERA_MODE_FORWARD) == 0) {
                blend = 0.0f;
            } else {
                // Unwrap the two angles so that the camera's lies between them
                if (forwardAngle > self->angle && backwardAngle > self->angle) {
                    if (backwardAngle < forwardAngle) {
                        forwardAngle -= TWO_PI;
                    } else {
                        backwardAngle -= TWO_PI;
                    }
                } else if (forwardAngle < self->angle && backwardAngle < self->angle) {
                    if (forwardAngle < backwardAngle) {
                        forwardAngle += TWO_PI;
                    } else {
                        backwardAngle += TWO_PI;
                    }
                }
                blend = (self->angle - backwardAngle) / (forwardAngle - backwardAngle);
                blend = blend * blend * (3.0f - 2.0f * blend);
            }
            f32 otherBlend = 1.0f - blend;
            placeDistance = blend * forwardDistance + otherBlend * backwardDistance;
            placeHeight = blend * forwardHeight + otherBlend * backwardHeight;
            screenX = blend * settings->screenOffsetX + otherBlend * -settings->screenOffsetX;
            screenY = settings->screenOffsetY;
        }
        break;
    }
    if (cam->snapping == 0) {
        SpringFollowCameraPlace(self, settings, &placeDistance, &placeHeight, dt);
    } else {
        self->distanceVelocity = self->heightVelocity = 0.0f;
    }
    Vec4 offset;
    ComputePolarOffset(&offset, placeAngle, placeDistance, placeHeight);
    Vec4 pos;
    Vu0::Set(pos, Vu0::Add(Vu0::Q(lookPoint), Vu0::Q(offset)));
    if (!zone || zone->skipsGeometryPush == 0) {
        if (cam->snapping != 0) {
            if (cam->hasSnapAngle == 0) {
                FindFreeFollowCameraPlace(self, &lookPoint, &pos, &pos);
            }
        } else if (g_followCameraPushDisabled == 0) {
            PushCameraOutOfGeometry(cam, &self->placedPosition, &pos, &pos);
        }
    }
    // That was the place of the near plane; the eye is behind it
    ConvertOffsetToCylindrical(&pos, &lookPoint, &placeAngle, &placeDistance, &placeHeight);
    self->placedPosition = pos;
    ComputePolarOffset(&offset, placeAngle, placeDistance, placeHeight);
    PlaceEyeBehindNearPlane(cam, lookPoint, offset, &pos);
    AimCameraAtPointWithSpring(cam, &lookPoint, &pos, screenX, screenY);
    self->angle = placeAngle;
    self->distance = placeDistance;
    self->height = placeHeight;
    // Only set for the sides the zone allows, and only used for those
    self->lastForwardAngle = forwardAngle;
    self->lastBackwardAngle = backwardAngle;
    FadeCameraObstructingParts(cam);
    self->justActivated = 0;
    CheckFollowCameraTargetInSight(self, &lookPoint);
}

// Snaps the camera when it has not seen the target for g_followCameraOutOfSightDelay. A camera that may pass
// through the geometry never looks, and a scene counts as seeing it.
void CheckFollowCameraTargetInSight(FollowCameraController* self, Vec4* center)
{
    u32 i;
    Camera* cam = self->owner;
    Collider* target = cam->controllers[0].target;
    if (g_padSelectFlags & PAD_SELECT_SCENE) {
        self->lastSeenTime = g_gameClock.time;
        return;
    }
    if ((self->zone && self->zone->skipsGeometryPush != 0) || g_followCameraPushDisabled != 0
        || g_gameClock.time - self->lastSeenTime < g_followCameraSightCheckDelay) {
        return;
    }
    Vec4 lo;
    Vec4 hi;
    Vec4 nearPoint;
    Vec4 probes[FOLLOW_CAMERA_PROBE_COUNT];
    Mat3 basis;
    // The probes stand around the target, facing the camera.
    // Bug: the box's top grows from its bottom, not from the top so far, so it only holds the last probe for sure.
    lo = hi = cam->position;
    basis.r[2] = g_unitZVector;
    Vu0::Set(basis.r[1], Vu0::NormalizeOr(
        Vu0::Cross(Vu0::Vec::Of(g_unitZVector), Vu0::Sub(Vu0::Vec::Of(target->worldPos), Vu0::Vec::Of(cam->position))),
        Vu0::Vec::Of(g_unitXVector)));
    Vu0::V(basis.r[0]) = Vu0::Cross(Vu0::Vec::Of(basis.r[2]), Vu0::Vec::Of(basis.r[1]));
    for (i = 0; i < FOLLOW_CAMERA_PROBE_COUNT; i++) {
        Vu0::Vec probe = Vu0::Add(Vu0::Vec::Of(target->worldPos),
                                  Vu0::Rotate(basis, Vu0::Vec::Of(g_followCameraProbeOffsets[i])));
        Vu0::V(lo) = Vu0::Min(Vu0::Vec::Of(lo), probe);
        Vu0::V(hi) = Vu0::Max(Vu0::Vec::Of(lo), probe);
        Vu0::V(probes[i]) = probe;
    }
    s32 count;
    Collider** list;
    PushBackMemoryMark();
    GatherCollidersInBox(g_currentWorld, NULL, &lo, &hi, HasCameraTree, NULL, &count, &list);
    for (i = 0; i < FOLLOW_CAMERA_PROBE_COUNT; i++) {
        f32 spanEnd;
        ProjectPointToCamera(cam, &probes[i], &nearPoint);
        nearPoint.z = cam->nearDistance;
        UnprojectCameraPoint(cam, &nearPoint, &nearPoint);
        if (FindFirstFreeSpan(count, list, &probes[i], &nearPoint, 0.0f, NULL, &spanEnd) != 0 && spanEnd >= 1.0f) {
            self->lastSeenTime = g_gameClock.time;
            break;
        }
    }
    PopBackMemoryMark();
    if (g_gameClock.time - self->lastSeenTime > g_followCameraOutOfSightDelay) {
        QueueCameraSnap(cam);
    }
}

// The clearance of a hit of a camera that stands still (MeshHitClearanceFn): how far the sphere is from the mesh.
f32 GetHitDepth(void* context, Vec4* center, Vec4* value, MeshHitEntry* hit)
{
    return hit->depth;
}

// Finds a place for a snapping camera that sees the target: the wanted one, or if the geometry hides it, the
// best of those round the look point (from), at the same distance and height.
void FindFreeFollowCameraPlace(FollowCameraController* self, Vec4* from, Vec4* wanted, Vec4* out)
{
    Vec4 lo;
    Vec4 hi;
    Vec4 freePoint;
    Vec4 best;
    Camera* cam = self->owner;
    Collider* target = cam->controllers[0].target;
    s32 count;
    Collider** list;
    PushBackMemoryMark();
    Vu0::Q(lo) = Vu0::Min(Vu0::Q(*from), Vu0::Min(Vu0::Q(*wanted), Vu0::Q(target->worldPos)));
    Vu0::Q(hi) = Vu0::Max(Vu0::Q(*from), Vu0::Max(Vu0::Q(*wanted), Vu0::Q(target->worldPos)));
    GatherCollidersInBox(g_currentWorld, NULL, &lo, &hi, HasCameraTree, NULL, &count, &list);
    // Look from a free point, as the target itself may stand in the geometry.
    // Bug: when the geometry covers the whole way, spanLo and spanHi keep what the last search left, at first garbage.
    FindNearestFreePointAround(count, list, &target->worldPos, &freePoint, FOLLOW_CAMERA_FREE_POINT_RADIUS);
    f32 spanLo;
    f32 spanHi;
    FindFirstFreeSpan(count, list, &freePoint, wanted, 0.0f, &spanLo, &spanHi);
    if (spanHi < 1.0f) {
        Vec4 offset;
        Vec4 candidate;
        Vec4 bestFree;
        self->mode = FOLLOW_CAMERA_MODE_FREE;
        f32 wantedAngle;
        f32 wantedDistance;
        f32 wantedHeight;
        ConvertOffsetToCylindrical(wanted, from, &wantedAngle, &wantedDistance, &wantedHeight);
        f32 bestScore = F32_MAX;
        f32 angle = 0.0f;
        // Try both sides in turn, wider each time, preferring a clear view and then a small angle, until
        // even a clear view at a wider angle would score worse
        do {
            ComputePolarOffset(&offset, wantedAngle + angle, wantedDistance, wantedHeight);
            Vu0::Q(candidate) = Vu0::Add(Vu0::Q(*from), Vu0::Q(offset));
            FindFirstFreeSpan(count, list, &freePoint, &candidate, 0.0f, &spanLo, &spanHi);
            f32 score = (FOLLOW_CAMERA_SEARCH_VIEW_COST - spanHi) * (fabsf(angle) + FOLLOW_CAMERA_SEARCH_ANGLE_BIAS);
            if (score < bestScore) {
                bestScore = score;
                Vu0::Q(bestFree) = Vu0::PointBetween(freePoint, candidate, spanHi);
            }
            angle = (angle <= 0.0f) ? -angle + FOLLOW_CAMERA_SEARCH_STEP : -angle;
            if (bestScore < (fabsf(angle) + FOLLOW_CAMERA_SEARCH_ANGLE_BIAS) * (FOLLOW_CAMERA_SEARCH_VIEW_COST - 1.0f)) {
                break;
            }
        } while (angle < PI);
        best = bestFree;
    } else {
        Vu0::Q(best) = Vu0::PointBetween(freePoint, *wanted, spanHi);
    }
    // Clear of the geometry; where that push is itself blocked, stop halfway into the free part
    ComputeConstrainedPushOut(cam, count, list, GetHitDepth, cam->nearClearance, cam->nearClearance, &best, &best, out);
    FindFirstFreeSpan(count, list, &best, out, 0.0f, &spanLo, &spanHi);
    if (spanHi != 1.0f) {
        Vu0::Q(*out) = Vu0::PointBetween(best, *out, (spanLo + spanHi) * 0.5f);
    }
    PopBackMemoryMark();
}
