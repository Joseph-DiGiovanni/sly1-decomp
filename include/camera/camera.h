// SPDX-License-Identifier: CC0-1.0
// The camera (Camera, descriptor g_cameraClass), one object the whole game uses (g_camera): its view and
// projection, the fog, the target it tracks, and the controllers that move it (camera_controller.h).
#ifndef CAMERA_H
#define CAMERA_H

#include "objects/base_object.h"
#include "camera/camera_controller.h"
#include "objects/placed_object.h"   // Vec4
#include "math/shapes.h"          // Mat4
#include "physics/collider_pose.h"
#include "math/ramp_profile.h"
#include "render/vertex_batch.h"     // FogTermBytes
#include "vu0.h"
#include "physics/mesh_hit_entry.h"
#include "u128.h"
#include "math/quadratic_curve.h"

struct CameraController;
struct Mat3;
struct Mat4A;
struct MeshHitEntry;
struct PadRecord;
struct PlacedObject;
struct Rgba;
struct Vec4;
struct Collider;   // collider.h

// Where the camera's target is this frame, which the controller in action gets.
struct CameraTargetPose {
    ColliderPose pose;      // as the target's capturePose method wrote it
    Vec4 lookAheadPosition; // pose.position plus the camera's sprung look-ahead offset
};

// Player::cameraSpringMode: which springs TrackCameraTarget runs for the player.
enum CameraSpringMode {
    CAMERA_SPRING_NORMAL = 0,       // look-ahead and look offsets at the normal rates
    CAMERA_SPRING_SLOW = 1,         // a weak look-ahead spring; the look offset only slows down
    CAMERA_SPRING_LOOK_POINT = 2    // the look-ahead offset as normal; the follow camera springs the look offset toward
                                    // the player's cameraLookPoint
};

// RemoveCameraControllers' flags: which fields an entry must match to be removed.
enum CameraControllerMatch {
    CAMERA_MATCH_PRIORITY = 1 << 0,
    CAMERA_MATCH_CONTROLLER = 1 << 1,
    CAMERA_MATCH_TARGET = 1 << 2,
    CAMERA_MATCH_ARGUMENT = 1 << 3,
    CAMERA_MATCH_ALL = CAMERA_MATCH_PRIORITY | CAMERA_MATCH_CONTROLLER | CAMERA_MATCH_TARGET | CAMERA_MATCH_ARGUMENT
};

// The stick ComputeCameraRelativeStickHeading reads.
enum CameraRelativeStick {
    CAMERA_RELATIVE_STICK_LEFT = 0,     // PadRecord::leftStick
    CAMERA_RELATIVE_STICK_RIGHT = 1     // PadRecord::rightStick
};

// UpdateOrbitCameraPlacement's flags.
enum CameraOrbitFlag {
    CAMERA_ORBIT_EASED = 1 << 0     // move toward the wanted orbit and view as damped springs (ignored while snapping)
};

// The priorities a controller is pushed at (PushCameraController): the highest one moves the camera.
enum CameraControllerPriority {
    CAMERA_PRIORITY_IDLE = 0,       // the idle controller, always there
    CAMERA_PRIORITY_FOLLOW = 1,     // the follow controller with no zone, on the active controllable
    CAMERA_PRIORITY_ZONE = 2,       // a camera zone's follow controller, plus the zone's controllerPriority (0 to 3)
    CAMERA_PRIORITY_TARGET = 6,     // the target controller: the Binocucom, a turret, a cutscene
    CAMERA_PRIORITY_SHOT = 7        // the shot controller: a camera shot's fixed view
};

// The field of view of what is drawn the same whatever the camera's zoom: the draw group on top of the scene
// (PrepareUnzoomedGroup) and the warp page.
#ifdef VERSION_EU
#define UNZOOMED_FIELD_OF_VIEW 0.975f
#else
#define UNZOOMED_FIELD_OF_VIEW 1.0f
#endif

#define CAMERA_TRACKED_OBJECT_CAPACITY 8
#define CAMERA_CONTROLLER_CAPACITY 8

// The camera's frame has its axes as rows: forward (the view direction), left and up. On the screen
// (ProjectPointToCamera, UnprojectCameraPoint) x is -left, y is up and the depth is forward.
struct Camera : BaseObject {
    Vec4 position;
    Vec4 planes[3];         // the four side planes' normals (sideNormals) as the sphere tests take them
                            //       (IsSphereInFrustum): their four x, their four y and their four z
    union {
        struct {
            Vec4 forward;
            Vec4 left;
            Vec4 up;
        };
        Mat3 rotationMatrix;
    };
    f32 zoomedDistanceScale; // distanceScale over fieldOfView, at least 1: every draw and fade distance is
                            //       scaled by it, so that zooming in shows things farther away
    Mat4A projection;
    Mat4A viewProjection;
    Mat4A inverseViewProjection;
    Vec4 sideNormals[4];    // the view's four side planes, through position
    f32 distanceScale;      // the level's scale of the draw distances
    f32 fieldOfView;        // the vertical field of view, in radians
    f32 fieldOfViewGoal;    // what fieldOfView eases toward
    f32 fieldOfViewSpeed;
    RampProfile fieldOfViewRamp;
    f32 aspectRatio;        // the view's width over its height
    f32 nearDistance;
    f32 farDistance;
    f32 nearClearance;      // how far geometry must stay from the middle of the near plane: to a corner of it, plus 1
    f32 projectionScaleX;   // the tangents of half the horizontal and half the vertical field of view
    f32 projectionScaleY;
    f32 fogNear;            // nothing nearer is fogged
    f32 fogFar;             // where the fog reaches fogStrength; it keeps thickening past it
    f32 fogStrength;        // the fog color's share at fogFar, 0 to 1; a model part's own fogStrength scales it
    Rgba fogColor;
    union {
        f32 fogTerms[4];    // the fog as the VU programs take it (ComputeCameraFogTerms)
        FogTermBytes fogTermBytes; // the same, as a vertex batch copies them
    };

    f32 shakeStartTime;     // the game time the last shake started
    s32 areaMask;           // the visibility areas seen from the camera's position; objects that cull by area
                            //       are drawn only when their mask holds all of it
    s32 snapQueued;         // the camera snaps on the next update
    s32 snapping;           // everything that springs or eases goes straight to its goal this frame
    s32 hasSnapAngle;
    f32 snapAngle;          // with hasSnapAngle, the follow camera's angle around its look point after the snap
    Vec4 aimOffset;         // added to the point aimed at, so that a new aim starts from where the camera was
    Vec4 aimOffsetVelocity; //       looking; it springs to zero (AimCameraAtPointWithSpring)
    Vec4 lookAheadOffset;   // from the target toward where it is heading, sprung (TrackCameraTarget)
    Vec4 lookAheadVelocity;
    Vec4 lookOffset;        // from the follow camera's look point toward the player's own look point, sprung
    Vec4 lookVelocity;
    u8 reserved[32];
    // The speeds of the orbit's springs (UpdateOrbitCameraPlacement): the camera's heading, pitch and
    // distance around orbitFocus, then the view's own yaw and tilt.
    f32 headingRate;
    f32 pitchRate;
    f32 distanceRate;
    f32 yawRate;
    f32 tiltRate;
    Vec4 orbitFocus;        // the point the camera was last placed around
    Collider* currentTarget; // the target tracked last; cleared when it is moved away at once
    CameraTargetPose targetPose; // where it is
    s32 trackedObjectCount;
    PlacedObject* trackedObjects[CAMERA_TRACKED_OBJECT_CAPACITY]; // objects flagged as tracked (Sly): what stands
                            //       between them and the camera fades (FadeCameraObstructingParts)
    f32 controllerSwitchTime; // the game time the controller in action took over
    Mat3 groundFrame;       // the camera's frame laid on the ground, x pointing back at it
    Mat3 billboardFrame;    // the camera's frame turned half round about its up axis: what faces the camera takes it
    s32 controllerCount;
    CameraControllerEntry controllers[CAMERA_CONTROLLER_CAPACITY]; // by priority; the first moves the camera
    IdleCameraController idleController;
    TargetCameraController targetController;
    MountedCameraController mountedController;
    ShotCameraController shotController;
    FollowCameraController followController;
};

typedef char check_Camera[sizeof(Camera) == 0x590 ? 1 : -1];

void InitCameraModule(void);
void ComputeTargetLookAheadOffset(Camera* camera, Collider* target, CameraTargetPose* targetPose, Vec4* out);
void SpringCameraVector(Camera* self, Vec4* pos, Vec4* vel, const Vec4* target, f32 stiffness, f32 damping, f32 dt);
void TrackCameraTarget(Camera* self, Collider* target, f32 dt, CameraTargetPose* targetPose);
void ResetCameraTracking(Camera* self, Collider* target, CameraTargetPose* targetPose);
void GetCameraTargetPose(Camera* self, Collider* target, CameraTargetPose* out, f32 dt);
void ComputeCameraFogTerms(Camera* self, f32* out, f32 factor);
void UpdateCameraProjection(Camera* self);
void InitCamera(Camera* self);
void SnapCurrentCameraFieldOfView(void* object, f32 fieldOfView);
void SetCurrentCameraNearDistance(void* object, f32 distance);
void SetCurrentCameraFarDistance(void* object, f32 distance);
void SetCurrentCameraFogNear(void* object, f32 distance);
void SetCurrentCameraFogFar(void* object, f32 distance);
void SetCurrentCameraFogStrength(void* object, f32 strength);
void SetCurrentCameraFogColor(void* object, const Rgba* color);
void SetCurrentCameraDistanceScale(void* object, f32 scale);
void SetCameraPosition(Camera* self, Vec4* position);
void SetCameraOrientation(Camera* self, const Mat3* orientation);
void SnapCameraFieldOfView(Camera* self, f32 fieldOfView);
void SetCameraNearDistance(Camera* self, f32 distance);
void SetCameraFarDistance(Camera* self, f32 distance);
void SetCameraFogNear(Camera* self, f32 distance);
void SetCameraFogFar(Camera* self, f32 distance);
void SetCameraFogStrength(Camera* self, f32 strength);
void SetCameraFogColor(Camera* self, const Rgba* color);
void SetCameraDistanceScale(Camera* self, f32 scale);
void ResetCamera(Camera* self, s32 placeAtStart);
void ClearCameraTrackedObjects(Camera* self);
void AddCameraTrackedObject(Camera* self, PlacedObject* object);
void RemoveCameraTrackedObject(Camera* self, PlacedObject* object);
s32 IsCameraObstacle(void* context, Collider* collider);
void FadeCameraObstructingParts(Camera* self);
void UpdateCamera(Camera* self, s32 endSnap, f32 dt);
void BuildCameraFacingFrames(Camera* self);
void UnprojectCameraPoint(Camera* camera, const Vec4* screen, Vec4* out);
void ProjectPointToCamera(Camera* camera, const Vec4* point, Vec4* out);
void UpdateCameraLocation(Camera* self);
void BuildViewProjectionMatrix(const Vec4* position, const Mat3* rotation, const Mat4A* projection, Mat4A* out);
void BuildFrustumSideNormals(Mat3* axes, Vec4* out, f32 halfWidth, f32 halfHeight);
void UpdateCameraMatrices(Camera* self);
void WriteCameraMatricesPacket(Camera* self);
void SetCameraPlacement(Camera* self, const Vec4* position, const Mat3* orientation);
void PlaceCameraLookingAt(Camera* self, const Vec4* eye, const Vec4* focus);
void ComputeOrbitRates(const Vec4* focus, const Vec4* eye, const Vec4* velocity, f32* headingRate, f32* pitchRate,
                       f32* distanceRate);
void ComputeOrbitVelocity(const Vec4* focus, const Vec4* eye, Vec4* velocity, f32 headingRate, f32 pitchRate,
                          f32 distanceRate);
void MoveCameraOrbitFocus(Camera* self, const Vec4* focus);
void UpdateOrbitCameraPlacement(Camera* self, s32 flags, const Vec4* eye, const Vec4* focus, s32 unusedMode,
                                f32 stiffness, f32 damping, f32 unusedScale, f32 screenOffsetX, f32 screenOffsetY,
                                f32 dt);
void ComputeCameraRelativeStickHeading(Camera* self, PadRecord* pad, s32 stick, f32* out);
void PushCameraController(Camera* self, s32 priority, CameraController* controller, Collider* target, void* argument);
void RemoveCameraControllers(Camera* self, s32 flags, s32 priority, CameraController* controller, Collider* target,
                             void* argument);
s32 ComputeCameraDistanceFade(Camera* self, u128 offset, f32* fade, f32 radius, f32 drawDistance);
void ConvertOffsetToCylindrical(const Vec4* point, const Vec4* origin, f32* angle, f32* dist, f32* height);
void ConvertOffsetToSpherical(const Vec4* point, const Vec4* origin, f32* heading, f32* pitch, f32* dist);
void SnapCamera(Camera* self, f32* angle);
void QueueCameraSnap(Camera* self);
void SnapCameraWithoutAngle(Camera* self);
void SetCameraAimOffsetFromScreenPoint(Camera* self, Vec4* point, f32 screenX, f32 screenY);
void AimCameraAtPointWithSpring(Camera* self, Vec4* target, Vec4* eye, f32 screenX, f32 screenY);
s32 FindFirstFreeSpan(s32 count, Collider** colliders, Vec4* from, Vec4* to, f32 minLength, f32* gapStart, f32* gapEnd);
void FindNearestFreePointAround(s32 count, Collider** colliders, Vec4* origin, Vec4* out, f32 radius);
void ComputeConstrainedPushOut(void* context, s32 count, Collider** colliders, MeshHitClearanceFn getClearance,
                               f32 radius, f32 limit, Vec4* center, Vec4* value, Vec4* out);
s32 HasCameraTree(void* context, Collider* collider);
f32 ComputeCameraHitClearance(Camera* self, Vec4* center, Vec4* velocity, MeshHitEntry* hit);
void PushCameraOutOfGeometry(Camera* self, Vec4* origin, Vec4* dest, Vec4* out);
void PushCameraViewMode(Camera* self, s32 mode);
s32 PopCameraViewMode(Camera* self);
s32 GetCameraViewMode(Camera* self);
void SetCameraFramedObject(Camera* self, PlacedObject* framedObject, f32 frameFraction, f32 framedRadius);
void StartCameraShake(Camera* self);
s32 IsSphereInCameraView(Camera* self, Vec4* center, f32 radius, f32 drawDistance);

extern Vec4 g_cameraResetPosition;
extern Vec4 g_cameraResetTarget;
extern f32 g_cameraDefaultFogNear;
extern f32 g_cameraDefaultFogFar;
extern f32 g_cameraDefaultFogStrength;
extern WordColor g_cameraDefaultFogColor;
extern RampProfile g_cameraDefaultRamp;
extern f32 g_cameraShakeDuration;
extern f32 g_cameraShakeAngularFrequency;
extern PaddedQuadratic g_cameraShakeFalloffCurve;
extern Vec4 g_cameraShakeOffset;
extern Vec4 g_cameraShakeRotation;
extern Vec4 g_cameraShakeProjectionScale;
extern Vec4 g_cameraShakeProjectionShift;
extern f32 g_cameraAimSpringStiffness;
extern f32 g_cameraAimSpringDamping;
extern f32 g_freePointRingSamples[];
extern f32 g_cameraProbeRadius;
extern f32 g_cameraProbeLimitMargin;
extern RampProfile g_cameraClearanceRamp;
extern Vec4 g_cameraProbeBoxMin;
extern Vec4 g_cameraProbeBoxMax;
extern Camera* g_camera;

// Snaps the current camera to a field of view to draw something at, and gives out the one it had and the one it was
// moving to, for RestoreFieldOfView.
static inline void OverrideFieldOfView(f32 fieldOfView, f32* savedFieldOfView, f32* savedGoal)
{
    *savedFieldOfView = g_camera->fieldOfView;
    *savedGoal = g_camera->fieldOfViewGoal;
    SnapCameraFieldOfView(g_camera, fieldOfView);
}

static inline void RestoreFieldOfView(f32 savedFieldOfView, f32 savedGoal)
{
    SnapCameraFieldOfView(g_camera, savedFieldOfView);
    g_camera->fieldOfViewGoal = savedGoal;
}

// Vu0::PlaneSigns of a sphere that reaches the inner side of all four planes.
#define CAMERA_ALL_PLANES_INSIDE 0xF0

// Whether any part of a sphere lies inside the view's four side planes. offset is its center from the camera's
// position; radius is a scale (Vu0::Scalar).
inline bool IsSphereInFrustum(const Camera* camera, u128 offset, u128 radius)
{
    return Vu0::PlaneSigns(Vu0::Q(camera->planes[0]), Vu0::Q(camera->planes[1]), Vu0::Q(camera->planes[2]), offset,
                           Vu0::Ones(), radius) == CAMERA_ALL_PLANES_INSIDE;
}

// The same for a radius in a float.
inline bool IsSphereInFrustum(const Camera* camera, u128 offset, f32 radius)
{
    return IsSphereInFrustum(camera, offset, Vu0::Scalar(radius));
}

// The same for Vecs.
inline bool IsSphereInFrustum(const Camera* camera, Vu0::Vec offset, Vu0::Vec radius)
{
    return Vu0::PlaneSigns(Vu0::Vec::Of(camera->planes[0]).q, Vu0::Vec::Of(camera->planes[1]).q,
                           Vu0::Vec::Of(camera->planes[2]).q, offset.q, Vu0::Ones(), radius.q) == CAMERA_ALL_PLANES_INSIDE;
}

#endif
