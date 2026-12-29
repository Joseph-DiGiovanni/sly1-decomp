// SPDX-License-Identifier: CC0-1.0
// What a collider tells the camera that follows it about itself each frame (its capturePose method).
#ifndef COLLIDER_POSE_H
#define COLLIDER_POSE_H

#include "common.h"
#include "objects/placed_object.h"

// ColliderPose::flags.
enum ColliderPoseFlag {
    COLLIDER_POSE_FLAG_NO_CAMERA_TURN = 0x1,    // the follow camera does not swing round with the collider's motion
};

// Which part of the target's motion swings the follow camera round.
enum CameraTurnAxis {
    CAMERA_TURN_AXIS_FROM_POSE = -1,    // CameraZone::turnAxisOverride only: as the pose has it
    CAMERA_TURN_AXIS_ACROSS = 0,        // the part across the view
    CAMERA_TURN_AXIS_ALONG = 1,         // the part along the view
};

struct ColliderPose {
    s32 flags;              // ColliderPoseFlag bits
    Vec4 position;          // where the camera looks
    Vec4 velocity;          // the collider's velocity; for a climbing Sly, his climbing speed along the climbable
    f32 heading;            // where a camera behind it sits, as an angle about it
    f32 lookAheadDistance;  // how far in front of it the camera looks
    f32 lastBusyTime;       // the last time Sly was not standing idle; for any other collider the present time
    s32 turnAxis;           // a CameraTurnAxis
};

#endif
