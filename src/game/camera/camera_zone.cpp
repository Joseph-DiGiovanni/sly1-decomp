// SPDX-License-Identifier: CC0-1.0
// The camera zones (camera_zone.h): when each is on, and where its rail puts the follow camera.
#include "common.h"
#include "objects/object_motion.h"
#include "system/game_clock.h"
#include "player/player_state.h"
#include "camera/camera_zone.h"
#include "camera/follow_camera.h"
#include "camera/camera.h"
#include "player/player.h"
#include "system/buffered_stream.h"
#include "vu0.h"
#include "math/value_range.h"
#include "objects/base_object.h"
#include "world/activation_group.h"
#include "math/matrix.h"
#include "physics/volume_tree.h"
#include "objects/placed_object.h"
#include "script/object_loading.h"
#include "player/controllable.h"
#include "math/vector_math.h"
#include "objects/path_curve.h"
#include "world/world.h"
#include "math/math_constants.h"
#include "objects/queued_call.h"
#include "libm/float_remainder.h"
#include "world/global_tables.h"
#include "sdk/memory_set.h"

// The zone's settings, or the default ones without a zone.
FollowCameraSettings* GetCameraZoneSettings(CameraZone* self)
{
    return self ? &self->cameraSettings : &g_cameraZoneSettingsDefaults;
}

// The placement curves BlendFollowCameraLookPoint makes for itself.
struct PlacementCurves {
    PaddedQuadratic axis[3];
    void Clear() { FillMemory(this, 0, sizeof(*this)); }
};

// Computes the point the follow camera looks at: between the target and its look-ahead position, then drawn
// toward the zone's rail by the settings' look scales.
void BlendFollowCameraLookPoint(FollowCameraSettings* settings, CameraTargetPose* targetPose, Vec4* out, CameraZone* zone)
{
    Vu0::Q(*out) = Vu0::PointBetween(targetPose->pose.position, targetPose->lookAheadPosition, settings->lookAheadBlend);
    if (zone) {
        Vec4 railPlace;
        PlacementCurves scales;
        Vec4 railDirection;
        scales.Clear();
        scales.axis[0].c[1] = settings->lookScale.x;
        scales.axis[1].c[1] = settings->lookScale.y;
        scales.axis[2].c[1] = settings->lookScale.z;
        // The scales are along the rail's axes, whatever frame the zone's own curves are in
        s32 savedCylindrical = zone->usesCylindricalFrame;
        zone->usesCylindricalFrame = 0;
        ComputeCameraZoneRailCoordinates(zone, out, &railPlace, &railDirection);
        PlaceFollowCameraOnRail(zone->railPosition, 0.0f, zone, &railPlace, scales.axis,
                                g_cameraZoneSettingsDefaults.placementRanges, FOLLOW_CAMERA_MODE_FORWARD, out);
        zone->usesCylindricalFrame = savedCylindrical;
    }
}

// Sets a camera zone's defaults. Its group is always active, wherever the camera is.
void InitCameraZone(CameraZone* self)
{
    InitPlacedObject(self);
    self->cameraSettings = g_cameraZoneSettingsDefaults;
    self->returnDriftRampTime = 2.0f;
    self->returnDriftSpeed = 1.0f;
    ForceGroupOn(self);
    self->enterDriftRampTime = 2.0f;
    self->enterDriftSpeed = 1.0f;
    self->turnAxisOverride = CAMERA_TURN_AXIS_FROM_POSE;
    self->leadCurve = g_cameraZoneLeadCurveDefault;
    self->leadRange = g_cameraZoneLeadRangeDefault;
    self->forcedState = CAMERA_ZONE_NOT_FORCED;
}

// Takes the zone out of the world: switched off, with no state update left in the queue.
void UnregisterCameraZone(CameraZone* self)
{
    UnregisterPlacedObject(self);
    SetCameraZoneState(self, CAMERA_ZONE_STATE_OFF);
    RemoveQueuedCalls(self->world, QUEUED_CALL_MATCH_ARG, NULL, self, -1, 0);
}

// Reads a camera zone: its place, its volume, its rail (a curve, or else a fixed frame) and its properties.
void LoadCameraZone(CameraZone* self, BufferedStream* stream)
{
    ReadStreamRotation(stream, &self->rot);
    ReadStreamVector3(stream, &self->pos);
    RecomputeObjectFrame(self);
    ReadVolumeTree(stream, &self->planeCount, &self->planes, &self->nodeCount, &self->volumeTree);
    s32 curveKind = ReadStreamS8(stream);
    if (curveKind != PATH_CURVE_KIND_NONE) {
        self->curve = CreatePathCurve(curveKind);
        READ_CURVE(self->curve, stream);
        self->unusedRailLength = self->curve->lengths[self->curve->count - 1];
    } else {
        ReadStreamRotation(stream, &self->fixedFrame);
        ReadStreamVector3(stream, &self->frameOrigin);
        self->unusedRailLength = 0.0f;
    }
    // Only a curve can be followed both ways
    self->allowedModes = self->curve ? (FOLLOW_CAMERA_MODE_RAIL | FOLLOW_CAMERA_MODE_FREE)
                                     : (FOLLOW_CAMERA_MODE_FORWARD | FOLLOW_CAMERA_MODE_FREE);
    ReadPropertyRecords(self, stream);
}

// Starts the zone like any placed object.
void StartCameraZone(CameraZone* self)
{
    StartPlacedObject(self);
}

// Switches the zone on or off: pushes the follow camera with the zone's settings, or takes it off again, and tells the
// zone's script.
void SetCameraZoneState(CameraZone* self, s32 state)
{
    if (self->state == state) {
        return;
    }
    switch (state) {
    case CAMERA_ZONE_STATE_ON:
        PushCameraController(g_camera, self->controllerPriority + CAMERA_PRIORITY_ZONE, &g_camera->followController,
                             self->watchedControllable, self);
        TriggerScriptEvent(self, SCRIPT_EVENT_ACTIVATED, 0, NULL);
        break;
    case CAMERA_ZONE_STATE_OFF:
        RemoveCameraControllers(g_camera, CAMERA_MATCH_ARGUMENT, -1, NULL, NULL, self);
        TriggerScriptEvent(self, SCRIPT_EVENT_DEACTIVATED, 0, NULL);
        break;
    }
    self->state = state;
    self->stateChangeTime = g_gameClock.time;
}

// Holds the zone in a state, or with CAMERA_ZONE_NOT_FORCED lets it follow the active controllable again, and
// updates it at once.
void SetCameraZoneForcedState(CameraZone* self, s32 value)
{
    if (value != self->forcedState) {
        self->forcedState = value;
        UpdateCameraZoneState(self, 0, 0);
    }
}

// Switches the zone by where the active controllable is, unless it is forced. A zone that does not
// update in the air stays as it is while Sly jumps, so that the camera does not change in mid-leap, except on
// a snap. Another controllable taking over switches the zone off first. A queued call (QueuedCallFn).
void UpdateCameraZoneState(CameraZone* self, s32 unusedSecond, s32 unusedThird)
{
    Vec4 localPos;
    Controllable* active = GetActiveControllable();
    if (!active) {
        return;
    }
    if (active != self->watchedControllable) {
        SetCameraZoneState(self, CAMERA_ZONE_STATE_OFF);
        self->watchedControllable = active;
    }
    s32 state;
    if (self->forcedState == CAMERA_ZONE_NOT_FORCED) {
        TransformPointBetweenFrames(NULL, self, &active->worldPos, &localPos);
        state = IsPointInsideFaceTree(self->volumeTree, &localPos) != 0;
    } else {
        state = self->forcedState;
    }
    if (self->updatesInAir == 0 && active == g_player && g_player->state == PLAYER_STATE_AIR
        && g_camera->snapping == 0 && self->forcedState == CAMERA_ZONE_NOT_FORCED) {
        return;
    }
    SetCameraZoneState(self, state);
}

// Per-frame update: queues the update of the zone's state for when everything has moved, unless it is forced off.
void UpdateCameraZone(CameraZone* self, f32 dt)
{
    UpdatePlacedObject(self, dt);
    if (self->forcedState != CAMERA_ZONE_STATE_OFF) {
        AppendQueuedCall(self->world, (QueuedCallFn)UpdateCameraZoneState, self, 0, 0);
    }
}

// Draws the zone like any placed object.
void DrawCameraZone(CameraZone* self, Camera* camera, FadedTransform* transform)
{
    DrawPlacedObject(self, camera, transform);
}

// Freezes or thaws the zone; a frozen one is off.
void SetCameraZoneFrozen(CameraZone* self, s32 frozen)
{
    SetPlacedObjectFrozen(self, frozen);
    if (frozen != 0) {
        SetCameraZoneState(self, CAMERA_ZONE_STATE_OFF);
    }
}

// Sets how much the look point follows the target off the rail; its height always does.
void SetCameraZoneLookScale(CameraZone* self, f32 scale)
{
    self->cameraSettings.lookScale.x = self->cameraSettings.lookScale.y = scale;
    self->cameraSettings.lookScale.z = 1.0f;
}

// Computes a world point's place in the rail's frame at the zone's rail position, and in *dir the rail's
// direction there, in the zone's own frame.
void ComputeCameraZoneRailCoordinates(CameraZone* self, Vec4* point, Vec4* out, Vec4* dir)
{
    Vec4 localPoint;
    Vec4 railPoint;
    Mat3 railFrame;
    TransformPointBetweenFrames(NULL, self, point, &localPoint);
    if (self->curve) {
        SAMPLE_CURVE_AT_LENGTH(self->curve, self->railPosition, &railPoint, dir);
        BuildBasisFromXAndZHint(dir, &g_unitZVector, &railFrame);
        Vu0::Q(*out) = Vu0::RotateTransposed(railFrame, Vu0::Sub(Vu0::Q(localPoint), Vu0::Q(railPoint)));
    } else if (self->hasCircularRail != 0) {
        Vec4 radial;
        ComputePolarOffset(&radial, self->railPosition / self->railRadius, self->railRadius, 0.0f);
        Vu0::Q(railPoint) = Vu0::Add(Vu0::Q(self->railCenter), Vu0::Q(radial));
        Vu0::Q(*dir) = Vu0::Normalize(Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(radial)));
        BuildBasisFromXAndZHint(dir, &g_unitZVector, &railFrame);
        Vu0::Q(*out) = Vu0::RotateTransposed(railFrame, Vu0::Sub(Vu0::Q(localPoint), Vu0::Q(railPoint)));
    } else {
        *dir = g_unitXVector;
        Vu0::Q(*out) = Vu0::RotateTransposed(self->fixedFrame, Vu0::Sub(Vu0::Q(localPoint), Vu0::Q(self->frameOrigin)));
    }
}

// Where along the rail the camera is, offset from the target's place there the way the target faces.
static inline f32 GetCameraRailPosition(f32 railPosition, f32 offset, s32 mode)
{
    return (mode != FOLLOW_CAMERA_MODE_FORWARD) ? railPosition - offset : railPosition + offset;
}

// Computes the follow camera's place in the world for a target at railPlace in the rail's frame: its own place
// there comes from the curves and ranges, offset along the rail. mode is FOLLOW_CAMERA_MODE_FORWARD, or
// FOLLOW_CAMERA_MODE_BACKWARD for the mirrored place of a target that faces the other way.
void PlaceFollowCameraOnRail(f32 railPosition, f32 offset, CameraZone* self, Vec4* railPlace, PaddedQuadratic* curves,
                             ValueRange* ranges, s32 mode, Vec4* out)
{
    Vec4 railOffset;
    Vec4 dir;
    Vec4 railPoint;
    Mat3 railFrame;
    Vec4 rotated;
    for (s32 i = 0; i < 3; i++) {
        PaddedQuadratic* curve = &curves[i];
        ValueRange* range = &ranges[i];
        railOffset[i] = range->Clamp(curve->Eval((*railPlace)[i]));
    }
    if (mode == FOLLOW_CAMERA_MODE_BACKWARD) {
        railOffset.x = -railOffset.x;
    }
    if (self->usesCylindricalFrame != 0) {
        ComputePolarOffset(&railOffset, railOffset.x, railOffset.y, railOffset.z);
    }
    if (self->curve) {
        f32 cameraPosition = GetCameraRailPosition(railPosition, offset, mode);
        SAMPLE_CURVE_AT_LENGTH(self->curve, cameraPosition, &railPoint, &dir);
        BuildBasisFromXAndZHint(&dir, &g_unitZVector, &railFrame);
        Vu0::Q(rotated) = Vu0::Rotate(railFrame, Vu0::Q(railOffset));
    } else if (self->hasCircularRail != 0) {
        f32 circumference = self->railRadius * TWO_PI;
        f32 cameraPosition = GetCameraRailPosition(railPosition, offset, mode);
        ComputePolarOffset(&railPoint, FloatRemainder(cameraPosition, circumference) / self->railRadius, self->railRadius, 0.0f);
        u128 tangent = Vu0::Cross(Vu0::Q(g_unitZVector), Vu0::Q(railPoint));
        Vu0::Q(railPoint) = Vu0::Add(Vu0::Q(railPoint), Vu0::Q(self->railCenter));
        Vu0::Q(dir) = Vu0::Normalize(tangent);
        BuildBasisFromXAndZHint(&dir, &g_unitZVector, &railFrame);
        Vu0::Q(rotated) = Vu0::Rotate(railFrame, Vu0::Q(railOffset));
    } else {
        railOffset.x += offset;
        railPoint = self->frameOrigin;
        Vu0::Q(rotated) = Vu0::Rotate(self->fixedFrame, Vu0::Q(railOffset));
    }
    Vu0::Q(railPoint) = Vu0::Add(Vu0::Q(railPoint), Vu0::Q(rotated));
    TransformPointBetweenFrames(self, NULL, &railPoint, out);
}
