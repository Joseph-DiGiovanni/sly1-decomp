// SPDX-License-Identifier: CC0-1.0
// The functions and globals of follow_camera.cpp: the methods of the follow camera's controller
// (FollowCameraController, camera_controller.h) and what tunes it.
#ifndef FOLLOW_CAMERA_H
#define FOLLOW_CAMERA_H

#include "camera/camera_zone.h"
#include "math/value_range.h"
#include "math/shapes.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"

struct CameraTargetPose;        // camera.h
struct FollowCameraController;  // camera_controller.h
struct MeshHitEntry;            // mesh_hit_entry.h
struct PadRecord;               // pad_record.h

void ActivateFollowCameraController(FollowCameraController* self, CameraZone* zone);
void DeactivateFollowCameraController(FollowCameraController* self, void* arg);
void HandleFollowCameraControllerPushed(FollowCameraController* self, void* arg);
void HandleFollowCameraControllerRemoved(FollowCameraController* self, void* arg);
void UpdateCameraZoneRailPosition(FollowCameraController* self, CameraTargetPose* targetPose);
void UpdateFollowCameraController(FollowCameraController* self, CameraTargetPose* targetPose, PadRecord* pad, f32 dt);
void CheckFollowCameraTargetInSight(FollowCameraController* self, Vec4* center);
f32 GetHitDepth(void* context, Vec4* center, Vec4* value, MeshHitEntry* hit);
void FindFreeFollowCameraPlace(FollowCameraController* self, Vec4* from, Vec4* wanted, Vec4* out);

extern f32 g_followCameraSightCheckDelay;
extern f32 g_followCameraOutOfSightDelay;
extern s32 g_followCameraPushDisabled;
extern FollowCameraSettings g_cameraZoneSettingsDefaults;
extern PaddedQuadratic g_cameraZoneLeadCurveDefault;
extern ValueRange g_cameraZoneLeadRangeDefault;
extern f32 g_followCameraTurnLimit;
extern f32 g_followCameraStickTurnSpeed;
extern f32 g_followCameraStickTurnAcceleration;
extern PaddedQuadratic g_followCameraTurnBoostCurve;
extern ValueRange g_followCameraTurnBoostRange;
extern RampProfile g_followCameraDriftRamp;
extern PaddedQuadratic g_followCameraTurnResumeCurve;
extern RampProfile g_followCameraTurnScaleRamp;
extern RampProfile g_followCameraRecenterRamp;
extern Vec4 g_followCameraProbeOffsets[];

#endif
