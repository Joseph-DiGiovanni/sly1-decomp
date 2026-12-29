// SPDX-License-Identifier: CC0-1.0
// PlacedObject (descriptor g_placedObjectClass), the parent of every object with a place in
// the world: a tree of frames with a model, pose sources that move it, a sound, a projector and a drop
// shadow. LoadPlacedObject reads the block of level data every placed object has (docs/DISC.md,
// "Objects").
#ifndef PLACED_OBJECT_H
#define PLACED_OBJECT_H

#include "objects/base_object.h"
#include "player/attack_kind.h"     // ATTACK_EVENT_SLOT_COUNT
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"
#include "math/value_range.h"

struct AimSpot;
struct AnimationPlayer;
struct BaseObject;
struct BufferedStream;
struct Mat4A;
struct ObjectLink;
struct PaddedQuadratic;
struct PortraitWindow;
struct ScriptListBuilder;
struct StateWalker;
struct StoredPoseSource;
struct ValueRange;
struct ModelPartState;  // model_part.h
struct ModelPart;       // model_part.h
struct PlacedObject;
struct PoseSource;          // pose_source.h
struct MaterialAnimator;    // material.h
struct LinkRecord;          // pose_source.h
struct TargetAimPoseSource; // pose_source.h
struct VelocityAimPoseSource; // pose_source.h
struct LinkedPoseSource;    // pose_source.h
struct TextureProjector;    // texture_projector.h
struct SoundParams;         // sound_params.h
struct Animation;           // animation.h
struct ObjectEvent;         // object_event.h
struct OscillatedPart;      // model_part.h
struct ModelBone;           // placed_model_parts.h
struct RampProfile;         // ramp_profile.h
struct FadedTransform;      // faded_transform.h
struct Camera;              // camera.h

// A vector (a position, a velocity, a matrix row), aligned to be moved whole.
struct __attribute__((aligned(16))) Vec4 {
    f32 x, y, z, w;

    // The component along an axis, 0 to 2 for x to z.
    f32& operator[](s32 axis) { return (&x)[axis]; }
    const f32& operator[](s32 axis) const { return (&x)[axis]; }
};

// A rotation. Row i is the object's axis i in its parent's frame; a vector turns as a row vector, v M
// (matrix.cpp).
struct Mat3 {
    Vec4 r[3];
};

inline void CopyMat3(Mat3* dst, const Mat3* src) { *dst = *src; }

// A spring's gains, copied as one quadword. Over a gap of x, a distance or an angle in radians, the pull is
// gains[2] * x * x + gains[1] * x + gains[0] (ComputePositionSpringAcceleration, ComputeRotationSpringAcceleration).
struct __attribute__((aligned(16))) SpringGains {
    f32 gains[4];
};

// How strongly a spring pulls over a gap of this length: the gap times this is the pull. The length must not be 0.
static inline f32 EvalSpringGains(const f32* gains, f32 length)
{
    return gains[2] * length + gains[1] + gains[0] / length;
}

// The same for a damping spring, whose pull at most closes the gap within a step of dt.
static inline f32 EvalDampingGains(const f32* gains, f32 length, f32 dt)
{
    f32 factor = EvalSpringGains(gains, length);
    f32 limit = 1.0f / dt;
    if (limit < factor) {
        factor = limit;
    }
    return factor;
}

// SelectMorphPreset's key for no preset.
#define MORPH_PRESET_NONE -1

// A set of morph weights in the level data (PlacedObject::morphPresets), which SelectMorphPreset picks by
// its key.
struct MorphPreset {
    s32 key;
    f32* values;            // a weight for each of the model's morph channels
};

// An object to start and take out of the tree when its owner starts (QueueObjectRemovalAtStart).
struct StartRemovalNode {
    s32 id;                 // of an object below the owner, or of the owner itself
    StartRemovalNode* next;
};

// The animation an object plays from its start (PlayStartAnimation).
struct AnimationStart {
    Animation* anim;        // the animation, or null to find it by key
    s32 key;                // its id; -1 for none
    s32 mode;               // an AnimationStartMode: what value is
    f32 value;
    f32 speedScale;         // the player's speed
};

// AnimationStart::mode: where in the animation it starts.
enum AnimationStartMode {
    ANIMATION_START_AT_TIME = 0,        // value is the time
    ANIMATION_START_AT_FRACTION = 1,    // value is a fraction of the length
    ANIMATION_START_AT_POSITION = 2,    // where the animation's path is nearest the object
};

// An object fading in or out (AddObjectFade): the opacity it is drawn with and how fast it changes
// (StepObjectFade). It runs on the object's clock.
struct ObjectFade {
    PlacedObject* owner;
    f32 level;              // 0 to 1
    f32 rate;               // per second
    ListLink link;          // in World::gameClockFades or stepClockFades
};

// A pulse of an object's outline color between two colors, along a sine (UpdateOutlinePulse). The colors
// are hue (degrees), saturation and value (0 to 255).
struct __attribute__((aligned(16))) OutlinePulse {
    s32 preset;             // the preset it was set from, or OUTLINE_PULSE_PRESET_NONE
    Vec4 highColor;         // at the top of the sine
    Vec4 lowColor;          // at its bottom
    f32 period;             // in seconds
};

// The presets (g_outlinePulsePresets), and the one a new pulse starts from. A pulse may have none.
#define OUTLINE_PULSE_PRESET_NONE -1
#define OUTLINE_PULSE_PRESET_COUNT 6
#define OUTLINE_PULSE_PRESET_DEFAULT 4

// The types of the placed object's slots, each taking the object as PlacedObject.
typedef void (*PlacedObjectFn)(PlacedObject* self);
typedef void (*PlacedObjectMoveFn)(PlacedObject* self, f32 dt, s32 parentMoved);
typedef void (*PlacedObjectStepFn)(PlacedObject* self, f32 dt);
typedef void (*PlacedObjectVectorFn)(PlacedObject* self, const Vec4* v);
typedef void (*PlacedObjectRotationFn)(PlacedObject* self, const Mat3* rot);
typedef void (*PlacedObjectPairFn)(PlacedObject* self, PlacedObject* other);
typedef void (*PlacedObjectPositionAheadFn)(PlacedObject* self, f32 lead, Vec4* pos, Vec4* vel);
typedef void (*PlacedObjectRotationAheadFn)(PlacedObject* self, f32 lead, Mat3* rot, Vec4* spin);
typedef void (*PlacedObjectDrawFn)(PlacedObject* self, Camera* camera, FadedTransform* transform);
typedef void (*PlacedObjectBoneMatricesFn)(PlacedObject* self, FadedTransform* transform);
typedef void (*PlacedObjectPoseFn)(PlacedObject* self, Vec4* pos, Vec4* vec);
typedef void (*PlacedObjectOffsetPoseFn)(PlacedObject* self, Mat3* rot, Vec4* v);
typedef void (*PlacedObjectMatrixFn)(PlacedObject* self, Mat3* rot);
typedef s32 (*PlacedObjectEventFn)(PlacedObject* self, ObjectEvent* ev);
typedef void (*PlacedObjectStateFn)(PlacedObject* self, s32 state);

// The slots PlacedObject adds; the first takes the place of the message receiver of the classes that are
// not placed.
#define PLACED_OBJECT_DESCRIPTOR_SLOTS \
    PlacedObjectMoveFn move;        /* move the object over a frame (MovePlacedObject) */ \
    PlacedObjectStepFn stepBeforeMove; /* run by move first: apply gravity and other forces (StepCollider) */ \
    PlacedObjectVectorFn setPosition; /* (SetPlacedObjectPosition) */ \
    PlacedObjectRotationFn setRotation; /* (SetPlacedObjectRotation) */ \
    PlacedObjectPairFn copyFrameFrom; /* move to other's place, with its motion (CopyPlacedObjectFrame) */ \
    PlacedObjectVectorFn setVelocity; /* (SetPlacedObjectVelocity) */ \
    PlacedObjectVectorFn setSpin;   /* (SetPlacedObjectSpin) */ \
    PlacedObjectPositionAheadFn getPositionAhead; /* its position and velocity in lead seconds (GetPlacedObjectPositionAhead) */ \
    PlacedObjectRotationAheadFn getRotationAhead; /* its rotation and spin in lead seconds (GetPlacedObjectRotationAhead) */ \
    PlacedObjectDrawFn drawTree; /* cull, fade and draw the object and its children (DrawPlacedObjectTree) */ \
    PlacedObjectDrawFn draw;        /* draw the object itself with a transform, null for its own frame (DrawPlacedObject) */ \
    PlacedObjectDrawFn queueModelParts; /* queue the model's parts, for draw (QueuePlacedObjectModelParts) */ \
    PlacedObjectBoneMatricesFn updateBoneMatrices; /* the bones' matrices, in the frame it is drawn in (UpdateModelBoneMatrices) */ \
    PlacedObjectPoseFn adjustPosePosition; /* adjust the position and velocity a pose source gives; 0 in every class */ \
    PlacedObjectOffsetPoseFn applyFrameOffsetToPose; /* turn a pose source's rotation by linkRecord's (ApplyObjectFrameOffsetToPose) */ \
    PlacedObjectMatrixFn removeFrameOffsetFromPose; /* undo applyFrameOffsetToPose (RemoveObjectFrameOffsetFromPose) */ \
    PlacedObjectFn chooseActivePoseSources; /* pick the source of each part of the pose (ChooseActivePoseSources) */ \
    PlacedObjectFn updateLinkConstraint; /* before drawing (UpdateLinkConstraint, SimulateChain) */ \
    PlacedObjectEventFn handleEvent; /* take an event, or refuse it (HasObjectEventFlags) */ \
    PlacedObjectFn showScreenElements; /* for the active controllable: show or hide its screen elements (ShowRaleighBossGauge); may be 0 */

// The descriptor of PlacedObject and of the placed classes with no slots of their own.
struct PlacedObjectDescriptor {
    ClassHead head;
    u32 flags;
    s32 size;
    OBJECT_DESCRIPTOR_SLOTS
    PLACED_OBJECT_DESCRIPTOR_SLOTS
    PlacedObjectStateFn setState;   // 0 here; in its place a pickup has setState and a collider applyPendingMove
};

// PlacedObjectModel::outlineFlags: how DrawModelPart draws the parts' outlines.
enum ModelOutlineFlag {
    MODEL_OUTLINE_HIDDEN = 0x1,         // no outlines
    MODEL_OUTLINE_OWN_COLOR = 0x2,      // in outlineColor, not the default color (SetObjectOutlineColor
                                        // and SetObjectTreeOutlineColor set it)
};

// A placed object's model (PlacedObject::model): ReadPlacedObjectModel reads it from the level
// stream, CopyPlacedObjectModel copies it when the object is cloned; StartPlacedObjectModel,
// BindModelBones and UpdateModelAnimators work on it, and each model part's draw request
// carries it.
struct PlacedObjectModel {
    s32 boneCount;
    ModelBone* bones;       // the objects its strips and outlines are skinned to
    s32* boneIds;           // their ids, as read (BindModelBones finds them)
    s32 partCount;
    ModelPart* parts;
    ModelPartState* partStates; // one a part
    u8 reserved[32];
    u32 outlineFlags;       // ModelOutlineFlag bits (DrawModelPart)
    union {
        u8 outlineColor[4]; // r, g, b, a: the outline color with MODEL_OUTLINE_OWN_COLOR
        u32 outlineColorWord; // the same, as the outline color setters store it
    };
    s32 morphWeightCount;   // the model's morph channels
    f32* morphWeights;      // the weight of each channel
    f32* defaultMorphWeights; // the weights as read, which morphWeights returns to
    OscillatedPart* oscillatedParts; // the parts an oscillator moves; the first one's oscillator also
                            // displaces what floats or stands on the object
    s32 animatorCount;      // the parts with an animator (ReadPlacedObjectModel and CopyModelPart
                            // count them)
    MaterialAnimator** animators; // the parts' animators, animatorCount of them (CollectModelAnimators);
                            // SetObjectScrollScale, SetObjectTreeCrossfadeRatio, ApplyConveyorBeltScroll
                            // and StartFloorSensor pick them by type
};

typedef char check_PlacedObjectModel[sizeof(PlacedObjectModel) == 0x58 ? 1 : -1];

struct ObjectSet;

// The activation groups an object can be in.
#define PLACED_OBJECT_GROUP_CAPACITY 4

// How many frames a root rests before it falls asleep (PlacedObject::restFrames).
#define REST_FRAMES_SETTLED 2

struct PlacedObject : BaseObject {
    ObjectList children;    // linked at BaseObject::next
    ListLink activeRootLink; // a root's link in World::activeRoots
    ListLink rootListLink;  // a root's link in World::rootPlacedObjects or stepClockRoots
    PlacedObject* root;     // the topmost object above it (itself at the top); null out of the tree
    PlacedObject* clusterOwner; // the root whose cluster it is in
    ListLink clusterLink;   // in its owner's cluster
    ObjectList cluster;     // the roots that start and freeze together with it, as they share activation
                            // groups, linked at clusterLink; kept by one of them, the owner
    s32 activationGroupCount;
    ObjectSet* activationGroups[PLACED_OBJECT_GROUP_CAPACITY]; // the groups it is in (RegisterActivationGroup)
    f32 outerFadeDistance;  // the draw distance of an object that culls as a whole (scaled by the camera's
                            // zoomedDistanceScale, plus boundRadius): it fades out over the last 400 units, scaled
                            // too; its activation group runs while the camera is within it (not scaled), in an area the
                            // object can be seen from
    f32 innerFadeDistance;  // the same for its parts' outlines
    s32 visibilityMask;     // the visibility areas it can be seen from, a bit each
    u8 reserved1[4];
    s32 savedLinearAnchorMode; // the modes of Collider::linearAnchor and angularAnchor, kept while the
    s32 savedAngularAnchorMode; // collider is frozen or held still (SetColliderFrozen, SetColliderHeldStill)
    Vec4 frozenVelocity;    // velocity and spin, kept while it is frozen
    Vec4 frozenSpin;        // (SetPlacedObjectFrozen)
    bool savedAnchorsLocked : 1; // Collider::anchorsLocked and treeLocked, kept while it is held still
    bool savedTreeLocked : 1;
    Mat3 rot;               // in the parent's frame
    Vec4 pos;               // in the parent's frame
    Mat3 worldRot;          // the same in the world (ComputePlacedObjectWorldFrame)
    Vec4 worldPos;
    Vec4 velocity;
    Vec4 spin;              // along the axis it turns about, in radians a second
    Vec4 acceleration;      // of this frame's forces (MovePlacedObject)
    Vec4 spinAcceleration;
    Vec4 initialPos;        // pos after loading, reparenting or reframing; the owner's pose sources start from it
                            // (InitStoredPoseSource, InitLinkedPoseSource)
    Mat3 initialRot;        // rot then, without the link record's fixed rotations
    Vec4 initialAngles;     // its Euler angles
    ObjectList poseSources; // linked at PoseSource::link, highest key first
    PoseSource* positionSource; // the source that gives the position
    PoseSource* rotationSource; // the source that gives the rotation and spin
    PoseSource* scaleSource;
    PoseSource** morphSources; // the source of each morph channel's weight, or null (ChooseActivePoseSources);
                            // QueuePlacedObjectModelParts applies them
    PoseSource* restPoseSource; // gives its initial pose, initialPos and initialRot (EnsureRestPoseSource)
    TargetAimPoseSource* targetAimSource; // turns it toward a target (EnsureTargetAimSource)
    VelocityAimPoseSource* velocityAimSource; // turns it along its velocity (SetVelocityAim)
    u8 reserved2[4];
    SpringGains* positionSpring; // what pulls it toward a pose source on a spring
    SpringGains* velocitySpring;
    SpringGains* rotationSpring;
    SpringGains* spinSpring;
    RampProfile* positionRamp; // how it approaches a pose source on a ramp
    RampProfile* rotationRamp;
    LinkRecord* linkRecord; // how it follows or constrains other objects; null for none
    s32 restFrames;         // a root's frames in a row with its whole tree at rest, up to REST_FRAMES_SETTLED
    PlacedObjectModel model;
    TextureProjector* projector; // throws its shadow or a light; null for none
    OutlinePulse* outlinePulse; // null for none
    f32 shadowRadiusScale;  // its drop shadow as a scale of the shadow cone, which is 100 units in radius and
    f32 shadowDepthScale;   // depth; no shadow at radius 0 (QueueObjectShadow)
    s32 frameStepClock;     // it runs on the frame-step clock, not the game's
    ObjectFade* objectFade; // null until it fades in or out
    f32 eventTimer;         // while it runs, its script's update events are dropped (SuppressScriptEvent)
    AnimationStart* animationStart; // the animation it starts with; null for none
    f32 extentRadius;       // the distance from the object's center to its bounds' corner (MoveEffectSystem,
                            // MoveParticleSystem); a breakable's blast reaches the larger of it and
                            // sphereRadius
    f32 boundRadius;        // the radius for culling and ranges
    SoundParams* soundParams; // its own sound; null for none
    u8 eventFlagsByAttack[ATTACK_EVENT_SLOT_COUNT]; // what each kind of attack does to it, by AttackEventSlot:
                            // ObjectEventFlag bits
    s32 morphPresetCount;
    MorphPreset* morphPresets;
    LinkedPoseSource* morphPresetSource; // gives the weights of the preset SelectMorphPreset picked last
    StartRemovalNode* removedAtStart; // the objects to take out of the tree at its start
    union {
        u64 flags;
        struct {
            s32 surfaceKind : 8; // a SurfaceKind (SetColliderSurfaceKind)
            s32 defaultPositionMode : 8; // the PoseSourceMode a new position source is given;
                            // POSE_SOURCE_MODE_UNSET leaves it its own
            s32 defaultRotationMode : 8; // the same for a new rotation source's
            u32 visibilityMaskMode : 2; // a PlacedVisibilityMaskMode
            u64 areaCullMode : 2; // a PlacedAreaCullMode
            u64 fadeCullMode : 2; // a PlacedFadeCullMode
            u32 followState : 2; // a PlacedFollowState
        };
        struct {
            u64 : 42;
            u64 mark : 4;   // only while a finder runs: on the asker's chain of ancestors, 1 + the distance
                            // above it (GatherObjectsWithId, CollectObjectInSearchScope); 0 otherwise
        };
        struct {
            u64 : 32;
            u64 hidden : 1; // PLACED_FLAG_HIDDEN
            u64 : 3;
            u64 cameraTracked : 1; // PLACED_FLAG_CAMERA_TRACKED
            u64 inActiveLists : 1; // PLACED_FLAG_IN_ACTIVE_LISTS
            u64 : 2;
            u32 groupMode : 2; // a PlacedGroupMode
        };
        struct {
            u64 : 35;
            u64 inLiquid : 1; // PLACED_FLAG_IN_LIQUID
        };
        struct {
            u32 flagsLo;
            u32 flagsHi;    // bits 32 up
        };
    };

    const PlacedObjectDescriptor* descriptor() const { return (const PlacedObjectDescriptor*)desc; }
};

typedef char check_PlacedObject[sizeof(PlacedObject) == 0x2D0 ? 1 : -1];
typedef char check_OutlinePulse[sizeof(OutlinePulse) == 0x40 ? 1 : -1];
typedef char check_PlacedObjectDescriptor[sizeof(PlacedObjectDescriptor) == 0xD0 ? 1 : -1];

// PlacedObject::followState (ComputeFollowSteering).
enum PlacedFollowState {
    FOLLOW_MOVING = 0,   // heading for the target
    FOLLOW_ARRIVED = 1,  // close to a slow target: facing as it does
};

// Bits of PlacedObject::flags above its byte fields, as bit numbers; the masks are below.
enum PlacedFlagBit {
    PLACED_FLAG_HIDDEN_BIT = 32,          // not drawn with its parent: hidden, or drawn by its owner alone
                                          // (a portrait's speaker, Sly's spinning cane)
    PLACED_FLAG_MESH_SHARED_BIT = 33,     // its geometry is in world space and used as loaded (LoadCollider)
    PLACED_FLAG_IN_LIQUID_BIT = 35,       // a collider in a liquid volume
    PLACED_FLAG_CAMERA_TRACKED_BIT = 36,  // in the camera's object list while attached (SetObjectCameraTracked)
    PLACED_FLAG_IN_ACTIVE_LISTS_BIT = 37, // a root in World::activeRoots: awake
    PLACED_FLAG_FROZEN_BIT = 38,          // frozen, and so are its children (SetPlacedObjectFrozen)
    PLACED_FLAG_REGROUP_QUEUED_BIT = 39,  // in the world's regroup queue (QueueObjectForRegroup)
    PLACED_FLAG_GROUP_MODE_SHIFT = 40,    // two bits: a PlacedGroupMode
    PLACED_FLAG_ROOT_TAKEN_BIT = 46,      // a root CreateAnimationPlayer has listed already
};

// How an object decides whether its activation group is active; the first to decide counts (UpdateGroupsNearCamera).
enum PlacedGroupMode {
    PLACED_GROUP_MODE_NEAR_CAMERA = 0,    // while the camera is near
    PLACED_GROUP_MODE_FORCE_ON = 1,       // keeps its group active
    PLACED_GROUP_MODE_FORCE_OFF = 2,      // keeps its group inactive
};

// The fade distances of an object and of a model's part: how the level data leaves one unset, and what it is
// then (the outer one as good as none).
#define FADE_DISTANCE_UNSET F32_MAX
#define DEFAULT_OUTER_FADE_DISTANCE 1.0e10f
#define DEFAULT_INNER_FADE_DISTANCE 2000.0f

// PlacedObject::surfaceKind: what a collider's surface is made of, the row of g_surfaceFriction and
// g_surfaceBounce its contacts take their friction and bounce from. The level data may give a collider any
// kind, also those without a name here.
enum SurfaceKind {
    SURFACE_KIND_DEFAULT = 0,             // most colliders
    SURFACE_KIND_EXPLOSIVE = 1,           // the explosives and the Decoys
    SURFACE_KIND_FLYING_BEE = 11,         // a bee in flight: no friction
    SURFACE_KIND_EXPLOSIVE_SHOT = 12,     // an explosive shot: no friction either
};

// PlacedObject::visibilityMaskMode: where visibilityMask comes from.
enum PlacedVisibilityMaskMode {
    PLACED_VISIBILITY_MASK_KEPT = 1,      // a child's: the mask is left as it is
    PLACED_VISIBILITY_MASK_QUERIED = 2,   // looked up in the world's area tree as it moves
};

// PlacedObject::areaCullMode: how the camera's areas cull the object.
enum PlacedAreaCullMode {
    PLACED_AREA_CULL_NONE = 0,
    PLACED_AREA_CULL_PER_PART = 1,        // each model part, by its own mask
    PLACED_AREA_CULL_WHOLE = 2,           // the object as a whole, by visibilityMask
};

// PlacedObject::fadeCullMode: how distance and the camera planes cull and fade the object.
enum PlacedFadeCullMode {
    PLACED_FADE_CULL_NONE = 0,
    PLACED_FADE_CULL_PER_PART = 1,        // each model part, by its own draw distances
    PLACED_FADE_CULL_WHOLE = 2,           // the object as a whole, by outerFadeDistance and innerFadeDistance
};

#define PLACED_FLAG_HIDDEN (1ULL << PLACED_FLAG_HIDDEN_BIT)
#define PLACED_FLAG_MESH_SHARED (1ULL << PLACED_FLAG_MESH_SHARED_BIT)
#define PLACED_FLAG_IN_LIQUID (1ULL << PLACED_FLAG_IN_LIQUID_BIT)
#define PLACED_FLAG_CAMERA_TRACKED (1ULL << PLACED_FLAG_CAMERA_TRACKED_BIT)
#define PLACED_FLAG_IN_ACTIVE_LISTS (1ULL << PLACED_FLAG_IN_ACTIVE_LISTS_BIT)
#define PLACED_FLAG_FROZEN (1ULL << PLACED_FLAG_FROZEN_BIT)
#define PLACED_FLAG_REGROUP_QUEUED (1ULL << PLACED_FLAG_REGROUP_QUEUED_BIT)
#define PLACED_FLAG_ROOT_TAKEN (1ULL << PLACED_FLAG_ROOT_TAKEN_BIT)
// The culling modes as masks of flags: the bit-fields, and fadeCullMode's PLACED_FADE_CULL_WHOLE.
#define PLACED_FLAG_AREA_CULL_MODE_MASK (3ULL << 26)
#define PLACED_FLAG_FADE_CULL_MODE_MASK (3ULL << 28)
#define PLACED_FLAG_FADE_CULL_WHOLE (2ULL << 28)

// Keeps the object's activation group active wherever the camera is (PLACED_GROUP_MODE_FORCE_ON).
inline void ForceGroupOn(PlacedObject* object)
{
    object->groupMode = PLACED_GROUP_MODE_FORCE_ON;
}

// The most frames between an object and the one its motion is worked out relative to; nothing checks it.
#define FRAME_CHAIN_CAPACITY 16

// An object's frame in another's: its position and rotation, and how both change.
struct MotionFrame {
    Vec4 pos;
    Vec4 vel;
    Vec4 spin;
    Mat3 rot;
};

// Writes one entry of a chain's frames (AccumulateFrameChain), each part where it is asked for.
static inline void StoreChainFrame(s32 depth, const MotionFrame& frame, Vec4* pos, Mat3* rot, Vec4* vel, Vec4* spin)
{
    if (pos) {
        pos[depth] = frame.pos;
    }
    if (rot) {
        rot[depth] = frame.rot;
    }
    if (vel) {
        vel[depth] = frame.vel;
    }
    if (spin) {
        spin[depth] = frame.spin;
    }
}

// What an object tells its listeners when its position is set (OBJECT_NOTIFY_MOVED): the world position
// before. A collider's notice has more fields after these.
struct MoveNotice {
    PlacedObject* object;   // the object that moved
    Vec4 before;
};

s32 IsVelocityNegligible(const Vec4* velocity);
s32 IsSpinNegligible(const Vec4* spin);
s32 IsAccelerationNegligible(const Vec4* acceleration);
s32 IsSpinAccelerationNegligible(const Vec4* acceleration);
void InitPlacedObject(PlacedObject* self);
void AttachPlacedObject(PlacedObject* self);
void RegisterPlacedObject(PlacedObject* self);
void DetachPlacedObject(PlacedObject* self);
void UnregisterPlacedObject(PlacedObject* self);
void SavePlacedObjectInitialFrame(PlacedObject* self);
void ReparentPlacedObject(PlacedObject* self, BaseObject* parent);
void ReframePlacedObject(PlacedObject* self, PlacedObject* frame);
void PostLoadPlacedObject(PlacedObject* self);
void StartPlacedObject(PlacedObject* self);
void PlayStartAnimation(PlacedObject* self);
void ResolveObjectLinks(BaseObject* self, s32 count, ObjectLink* links);
void UpdateObjectTree(PlacedObject* self, f32 dt);
void UpdatePlacedObject(PlacedObject* self, f32 dt);
void InvalidateObjectLighting(PlacedObject* self);
void RecomputePlacedObjectFrame(PlacedObject* self);
void ComputePlacedObjectWorldFrame(PlacedObject* self);
void BeginPlacedObjectMove(PlacedObject* self, f32 dt);
void MovePlacedObject(PlacedObject* self, f32 dt, s32 parentMoved);
void ComputeObjectFrameAhead(PlacedObject* self, PlacedObject* top, f32 lead, Vec4* pos, Mat3* rot, Vec4* vel,
                             Vec4* spin);
void TransformStateAhead(PlacedObject* self, PlacedObject* top, f32 lead, Vec4* pos, Mat3* rot, Vec4* vel, Vec4* spin);
void BuildPlacedObjectTransform(PlacedObject* self, FadedTransform* src, FadedTransform* dst);
void QueueObjectShadow(PlacedObject* self, Camera* camera, FadedTransform* transform);
void DrawPlacedObjectTree(PlacedObject* self, Camera* camera, FadedTransform* transform);
void DrawPlacedObject(PlacedObject* self, Camera* camera, FadedTransform* transform);
void QueuePlacedObjectModelParts(PlacedObject* self, Camera* camera, FadedTransform* src);
void DrawBeamBetweenPoints(PlacedObject* self, Camera* camera, Vec4* from, Vec4* to, f32 width, f32 fade);
void SetObjectTreeOutlineColor(PlacedObject* self, u32 rgba);
void SetObjectOutlineColor(PlacedObject* self, u32 rgba);
void UpdateOutlinePulse(PlacedObject* self, f32 dt);
void SetObjectTreePortraitWindow(PlacedObject* self, PortraitWindow* window);
void EnsureObjectFade(PlacedObject* self);
void FadeInPlacedObject(PlacedObject* self, f32 time);
void FadeOutPlacedObject(PlacedObject* self, f32 time);
void BuildCameraFacingMatrix(PlacedObject* object, Camera* camera, s32 facing, const Vec4* pos, Mat4A* matrix);
void ClonePlacedObject(PlacedObject* self, PlacedObject* src);
void CopyPlacedObject(PlacedObject* self, PlacedObject* src);
void HandlePlacedObjectNotification(PlacedObject* self, s32 kind, void* arg);
void SetPlacedObjectPosition(PlacedObject* self, const Vec4* pos);
void SetPlacedObjectRotation(PlacedObject* self, const Mat3* rot);
void SetPlacedObjectVelocity(PlacedObject* self, const Vec4* velocity);
void SetPlacedObjectVelocityFromFloats(PlacedObject* self, f32 x, f32 y, f32 z);
void SetPlacedObjectSpin(PlacedObject* self, const Vec4* spin);
void SetPlacedObjectSpinFromFloats(PlacedObject* self, f32 x, f32 y, f32 z);
void SetPlacedObjectLocalVelocity(PlacedObject* self, const Vec4* localVel);
void GetPlacedObjectLocalVelocity(PlacedObject* self, Vec4* out);
void CopyPlacedObjectFrame(PlacedObject* self, PlacedObject* other);
void ComputeObjectMotionInFrame(PlacedObject* self, PlacedObject* top, Vec4* point, Vec4* vel, Vec4* spin, Vec4* accel,
                                Vec4* spinAccel);
void AccumulateFrameChain(PlacedObject* self, PlacedObject* top, s32 depthCount, Vec4* pos, Mat3* rot, Vec4* vel,
                          Vec4* spin);
void TransformStateToAncestorFrame(PlacedObject* self, PlacedObject* top, Vec4* pos, Mat3* rot, Vec4* vel, Vec4* spin);
void TransformPointBetweenFrames(PlacedObject* from, PlacedObject* to, const Vec4* in, Vec4* out);
void TransformDirectionBetweenFrames(PlacedObject* from, PlacedObject* to, const Vec4* in, Vec4* out);
void TransformRotationBetweenFrames(PlacedObject* from, PlacedObject* to, Mat3* in, Mat3* out);
s32 HasSelfDrivenPoseSource(PlacedObject* self);
void ReleaseSelfDrivenPoseSources(PlacedObject* self);
void ConvertMotionBetweenObjectFrames(PlacedObject* from, PlacedObject* to, Vec4* point, Vec4* inVel, Vec4* inSpin,
                                      Vec4* inAccel, Vec4* inSpinAccel, Vec4* outVel, Vec4* outSpin, Vec4* outAccel,
                                      Vec4* outSpinAccel);
void ComputeFollowSteering(f32 dt, f32 currentHeading, PlacedObject* self, PaddedQuadratic* curve, ValueRange* limits,
                           f32* heading, f32* pitch, f32* speed);
s32 ListObjectChildren(PlacedObject* self, ScriptListBuilder* builder);
PoseSource* CreateTrackPoseSource(BaseObject* owner);
void LoadPlacedObject(PlacedObject* self, BufferedStream* stream);
void LoadLinkRecord(PlacedObject* self, BufferedStream* stream);
void ResolveLinkRecordObjects(PlacedObject* self);
void ApplyObjectFrameOffsetToPose(PlacedObject* self, Mat3* rotation, Vec4* spin);
void RemoveObjectFrameOffsetFromPose(PlacedObject* self, Mat3* rotation);
void StorePlacedObjectLocalVelocity(PlacedObject* self, const Vec4* localVel);
void StorePlacedObjectLocalSpin(PlacedObject* self, const Vec4* localSpin);
AnimationStart* EnsureAnimationStart(PlacedObject* self);
void SetObjectShadowRadius(PlacedObject* self, f32 radius);
void GetObjectShadowRadius(PlacedObject* self, f32* out);
void SetObjectShadowDepth(PlacedObject* self, f32 depth);
void GetObjectShadowDepth(PlacedObject* self, f32* out);
TextureProjector* EnsureProjector(PlacedObject* self);
void SetProjectorPresent(PlacedObject* self, s32 present);
void SetProjectorImage(PlacedObject* self, s32 key);
void SetProjectorNearHalfWidth(PlacedObject* self, f32 halfWidth);
void SetProjectorFarHalfWidth(PlacedObject* self, f32 halfWidth);
void SetProjectorNearDistance(PlacedObject* self, f32 distance);
void SetProjectorFarDistance(PlacedObject* self, f32 distance);
void SetProjectorAngle(PlacedObject* self, f32 degrees);
void SetProjectorUp(PlacedObject* self, Vec4* up);
void SetProjectorShadowCasterId(PlacedObject* self, s32 shadowCasterId);
TextureProjector* GetProjector(PlacedObject* self);
void GetProjectorPresent(PlacedObject* self, s32* out);
void GetProjectorImage(PlacedObject* self, s32* out);
void GetProjectorNearHalfWidth(PlacedObject* self, f32* out);
void GetProjectorFarHalfWidth(PlacedObject* self, f32* out);
void GetProjectorNearDistance(PlacedObject* self, f32* out);
void GetProjectorFarDistance(PlacedObject* self, f32* out);
void GetProjectorAngle(PlacedObject* self, f32* out);
void GetProjectorUp(PlacedObject* self, Vec4* out);
void GetRotationDegrees(PlacedObject* self, f32* out);
void SetRotationDegrees(PlacedObject* self, f32* degrees);
void EnsureRestPoseSource(PlacedObject* self);
void EnsureTargetAimSource(PlacedObject* self);
void ChooseActivePoseSources(PlacedObject* self);
void InsertPoseSource(PlacedObject* self, PoseSource* source);
void SortPoseSources(PlacedObject* self);
AnimationPlayer* FindObjectAnimationPlayer(PlacedObject* self, s32 animationId);
StateWalker* FindObjectStateWalker(PlacedObject* self, s32 graphId);
AnimationPlayer* FindDrivingAnimationPlayer(PlacedObject* object);
void AddOffsetPoseSource(PlacedObject* self, s32 key, StoredPoseSource** out);
s32 IsObjectTreeAtRest(PlacedObject* self);
void ResetRootRestFrames(PlacedObject* self);
void SetScaledPositionSpring(PlacedObject* self, f32 scale);
void SetPositionSpring(PlacedObject* self, SpringGains* gains);
void SetScaledVelocitySpring(PlacedObject* self, f32 scale);
void SetVelocitySpring(PlacedObject* self, SpringGains* gains);
void SetScaledRotationSpring(PlacedObject* self, f32 scale);
void SetRotationSpring(PlacedObject* self, SpringGains* gains);
void SetScaledSpinSpring(PlacedObject* self, f32 scale);
void SetSpinSpring(PlacedObject* self, SpringGains* gains);
void SetScaledPositionRamp(PlacedObject* self, f32 scale);
void SetPositionRampAccelScale(PlacedObject* self, f32 scale);
void SetPositionRamp(PlacedObject* self, RampProfile* profile);
void SetScaledRotationRamp(PlacedObject* self, f32 scale);
void SetRotationRampAccelScale(PlacedObject* self, f32 scale);
void SetRotationRamp(PlacedObject* self, RampProfile* profile);
void SetDefaultPositionMode(PlacedObject* self, s8 mode);
void SetDefaultRotationMode(PlacedObject* self, s8 mode);
void SetRestPositionEnabled(PlacedObject* self, s32 enabled);
void SetGroupAlwaysActive(PlacedObject* self, s32 enabled);
void SetGroupActivityMode(PlacedObject* self, u32 mode);
void GetGroupActivityMode(PlacedObject* self, u32* out);
void SetRestPositionMode(PlacedObject* self, s32 mode);
void SetRestRotationEnabled(PlacedObject* self, s32 enabled);
void SetRestRotationMode(PlacedObject* self, s32 mode);
void SetRestPoseSourceKey(PlacedObject* self, s32 key);
void SetAimRotationMode(PlacedObject* self, s32 mode);
void SetAimRange(PlacedObject* self, f32 range);
void GetAimRange(PlacedObject* self, f32* out);
void SetAimYawCurve(PlacedObject* self, PaddedQuadratic* curve);
void GetAimYawCurve(PlacedObject* self, PaddedQuadratic* out);
void SetAimYawLimits(PlacedObject* self, ValueRange* limits);
void GetAimYawLimits(PlacedObject* self, ValueRange* out);
void SetAimPitchCurve(PlacedObject* self, PaddedQuadratic* curve);
void GetAimPitchCurve(PlacedObject* self, PaddedQuadratic* out);
void SetAimPitchLimits(PlacedObject* self, ValueRange* limits);
void GetAimPitchLimits(PlacedObject* self, ValueRange* out);
void SetAimNearKey(PlacedObject* self, s32 key);
void GetAimNearKey(PlacedObject* self, s32* out);
void SetAimFarKey(PlacedObject* self, s32 key);
void GetAimFarKey(PlacedObject* self, s32* out);
void SetAimTargetId(PlacedObject* self, s32 id);
void GetAimTargetId(PlacedObject* self, s32* out);
void SetAimTarget(PlacedObject* self, BaseObject* target);
void GetAimTarget(PlacedObject* self, BaseObject** out);
void ClearAimHold(PlacedObject* self);
void SetAimHold(PlacedObject* self);
void SetVelocityAim(PlacedObject* self, s32 rotationMode, f32 tiltScale, f32 sampleTime);
AimSpot* FindOrCreateAimSpot(PlacedObject* self);
void SetAimSpotAttackMask(PlacedObject* self, s32 mask);
void SetAimSpotRadius(PlacedObject* self, f32 radius);
void SetAimSpotEnabled(PlacedObject* self, s32 enabled);
void SetObjectScrollScale(PlacedObject* self, f32 scaleU, f32 scaleV);
void SetObjectTreeCrossfadeRatio(PlacedObject* self, f32 ratio);
void EnsureSoundParams(PlacedObject* self);
void SetObjectSoundId(PlacedObject* self, s32 soundId);
void ChangeObjectSound(PlacedObject* self, s32 soundId);
void GetObjectSoundId(PlacedObject* self, s32* out);
void SetObjectSoundFarRange(PlacedObject* self, f32 range);
void GetObjectSoundFarRange(PlacedObject* self, f32* out);
void SetObjectSoundNearRange(PlacedObject* self, f32 range);
void SetObjectSoundInterval(PlacedObject* self, ValueRange* interval);
void GetObjectSoundNearRange(PlacedObject* self, f32* out);
void SetObjectSoundVolume(PlacedObject* self, f32 volume);
void SetObjectSoundDopplerScale(PlacedObject* self, f32 scale);
void GetObjectSoundDopplerScale(PlacedObject* self, f32* out);
void SetObjectPlayingSoundVolume(PlacedObject* self, f32 volume);
void GetObjectSoundVolume(PlacedObject* self, f32* out);
void SetObjectSoundPitch(PlacedObject* self, f32 pitch);
void SetObjectPlayingSoundPitch(PlacedObject* self, f32 pitch);
void GetObjectSoundPitch(PlacedObject* self, f32* out);
void GetObjectSoundInterval(PlacedObject* self, ValueRange* out);
void PlayObjectSound(PlacedObject* self, s32 soundId, ValueRange* interval, f32 farRange, f32 nearRange, f32 volume);
void StopObjectSound(PlacedObject* self);
void EnsureOutlinePulse(PlacedObject* self);
void SetOutlinePulsePreset(PlacedObject* self, s32 preset);
void GetOutlinePulsePreset(PlacedObject* self, s32* out);
void SetOutlinePulseHighColor(PlacedObject* self, Vec4* hsv);
void GetOutlinePulseHighColor(PlacedObject* self, Vec4* out);
void SetOutlinePulseLowColor(PlacedObject* self, Vec4* hsv);
void GetOutlinePulseLowColor(PlacedObject* self, Vec4* out);
void SetOutlinePulsePeriod(PlacedObject* self, f32 period);
void GetOutlinePulsePeriod(PlacedObject* self, f32* out);
void SetMeleeEventFlags(PlacedObject* self, s32 flags);
void GetMeleeEventFlags(PlacedObject* self, s32* out);
void SetCaneEventFlags(PlacedObject* self, s32 flags);
void GetCaneEventFlags(PlacedObject* self, s32* out);
void SetDiveEventFlags(PlacedObject* self, s32 flags);
void GetDiveEventFlags(PlacedObject* self, s32* out);
void SetJumpAttackEventFlags(PlacedObject* self, s32 flags);
void GetJumpAttackEventFlags(PlacedObject* self, s32* out);
void SetProjectileEventFlags(PlacedObject* self, s32 flags);
void GetProjectileEventFlags(PlacedObject* self, s32* out);
void SetDiveLandingEventFlags(PlacedObject* self, s32 flags);
void GetDiveLandingEventFlags(PlacedObject* self, s32* out);
s32 HasObjectEventFlags(PlacedObject* self, ObjectEvent* event);
void SelectMorphPreset(PlacedObject* self, s32 key);
void SetObjectCameraTracked(PlacedObject* self, s32 tracked);
void SetPlacedObjectFrameStepClock(PlacedObject* self, s32 on);
void SetPlacedObjectHidden(PlacedObject* self, s32 hidden);
void GetPlacedObjectHidden(PlacedObject* self, s32* out);
void SetFollowObjects(PlacedObject* self, PlacedObject* positionTarget, PlacedObject* rotationTarget);

#include "render/texture_projector.h"

extern TextureProjector g_defaultProjector;
extern SpringGains g_defaultPositionSpring;
extern SpringGains g_defaultVelocitySpring;
extern SpringGains g_defaultRotationSpring;
extern SpringGains g_defaultSpinSpring;
extern RampProfile g_defaultPositionRamp;
extern RampProfile g_defaultRotationRamp;
extern RampProfile g_fadeRampProfile;
extern PaddedQuadratic g_defaultFollowSpeedCurve;
extern ValueRange g_defaultFollowSpeedLimits;
extern OutlinePulse g_outlinePulsePresets[OUTLINE_PULSE_PRESET_COUNT];

#endif
