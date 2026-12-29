// SPDX-License-Identifier: CC0-1.0
// The effects: short-lived things that each show an object, moved, sized and faded by curves over their
// life, or a beam. An effect system (EffectSystem, effect_system.h) keeps, moves, updates and draws them.
// What an effect does is up to its kind, whose methods CreateEffect gives it.
// They are made one at a time by the code that needs them, or in numbers from an effect spawner's
// settings (SpawnEffects, effect_spawner.h). Particles are a system of their own (particle_system.h).
#ifndef EFFECT_H
#define EFFECT_H

#include "common.h"
#include "objects/placed_object.h"
#include "math/shapes.h"
#include "math/velocity_step.h"
#include "objects/base_object.h"
#include "math/quadratic_curve.h"
#include "math/value_range.h"

struct BaseObject;
struct FadedTransform;
struct Mat3;
struct Mat4A;
struct PlacedObject;
struct Vec4;
struct World;
struct Camera;
struct Collider;
struct Effect;
struct EffectSystem;
struct Oscillator;
struct SpawnSettings;
struct TriggeredEffect;

// The phases of a dashed outline.
enum DashedOutlinePhase {
    DASHED_OUTLINE_UNSTARTED = -1,
    DASHED_OUTLINE_FADE_IN = 0,         // 0.25 s
    DASHED_OUTLINE_STEADY = 1,          // until it is told to fade out
    DASHED_OUTLINE_FADE_OUT = 2,        // 0.5 s, then it ends
};

// The kinds of effects. There is no kind 1.
enum EffectKind {
    EFFECT_KIND_NONE = -1,
    EFFECT_KIND_BASIC = 0,
    EFFECT_KIND_DROPLET = 2,            // a drop of water that splashes up and falls back
    EFFECT_KIND_BUBBLE = 3,             // rises through a liquid, wobbling; unused
    EFFECT_KIND_RIPPLE = 4,             // a ring that spreads on a liquid's surface
    EFFECT_KIND_GROWING = 5,
    EFFECT_KIND_SHRINKING_FALL = 6,
    EFFECT_KIND_DROPPING = 7,
    EFFECT_KIND_SPARK = 8,              // a short beam along its velocity
    EFFECT_KIND_SCALED = 9,
    EFFECT_KIND_TRAIL_SEGMENT = 10,     // a piece of the trail behind an effect or an object
    EFFECT_KIND_BLAST = 11,             // an explosion's flash, which leaves smoke; unused
    EFFECT_KIND_SMOKE = 12,             // a puff of smoke
    EFFECT_KIND_WIDE_TRAIL_SEGMENT = 13,
    EFFECT_KIND_SHORT_DROPLET = 14,     // unused
    EFFECT_KIND_FLASH_EMITTER = 15,     // goes around an object and flashes as it comes round to the camera's side
    EFFECT_KIND_COLLECT_FLIGHT = 16,    // flies a collected coin, extra life or clue bottle to its place on the screen
    EFFECT_KIND_LONG_SPARK = 17,
    EFFECT_KIND_DASHED_OUTLINE = 18,    // the dashes around what the Binocucom can mark
    EFFECT_KIND_SPLATTER = 19,          // a blob of goo, lava or water that leaves a stain where it hits
    EFFECT_KIND_HIT_MARK = 20,          // a stain or a stuck piece, held on the object hit
    EFFECT_KIND_TUMBLING = 21,          // a flat piece that flutters and sticks where it hits
    EFFECT_KIND_RAY = 22,               // a beam to the first collider in its way
    EFFECT_KIND_SHARD = 23,             // a fast piece that may bounce, or strike what it hits
    EFFECT_KIND_DEBRIS = 24,            // a spinning piece that bounces about: what is left of broken things
    EFFECT_KIND_GLINT = 25,             // the glint of a pickup
    EFFECT_KIND_KEY_FLIGHT = 26,        // flies a key to or from the lock it opens, or a collected one into the hand
    EFFECT_KIND_TRAIL_EMITTER = 27,     // a piece that triggers another effect along its way
};

// What a trail segment's far end follows (Effect::anchor).
enum TrailAnchor {
    TRAIL_ANCHOR_FIXED = 0,             // nothing: it is a point of its own (prevPos)
    TRAIL_ANCHOR_EFFECT = 1,            // an effect (anchorEffect)
    TRAIL_ANCHOR_OBJECT = 2,            // a placed object (anchorObject)
    TRAIL_ANCHOR_NEXT_SEGMENT = 3,      // the segment laid after it, which anchorEffect is not set to
};

// The methods of an effect kind.
struct EffectMethods {
    void (*init)(Effect* self, const Vec4* pos, f32 scale, Collider* target);     // sets it up, right after CreateEffect
    void (*applySpawnSettings)(Effect* self, SpawnSettings* settings);      // takes what a spawner's settings hold for the kind
    void (*release)(Effect* self);                                          // when the last use of it goes
    void (*move)(Effect* self, f32 dt);
    void (*update)(Effect* self, f32 dt);
    void (*draw)(Effect* self, Camera* camera);
    void (*checkTarget)(Effect* self, s32 inside);                          // told whether it is in its target, in a shared system
    s32 (*handleContact)(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal); // returns whether it accepts the contact
};

// Where a collected thing flies to (EFFECT_KIND_COLLECT_FLIGHT). The points and velocities are on the screen:
// x and y from -1 to 1, z the depth.
struct CollectFlightParams {
    Vec4 endPoint;
    Vec4 endVelocity;
    Vec4 minStartVelocity;          // it starts with a random velocity between these two
    Vec4 maxStartVelocity;
    Vec4 spinAxis;
    PaddedQuadratic sizeCurve;
    void (*onArrive)(void* source); // hands the player what was collected
    u8 reserved[12];
};

struct Effect {
    const EffectMethods* vt;
    s32 kind;                       // EffectKind
    s32 uses;                       // freed when the last one goes (ReleaseEffect)
    EffectSystem* system;           // whose list it is in
    Effect* next;
    Effect* prev;
    f32 start;                      // the game time it starts
    f32 life;                       // in seconds
    BaseObject* object;             // what it shows
    Collider* target;               // the body it ends in (a droplet's liquid), or leaves (a bubble's)
    u8 reserved0[8];
    PaddedQuadratic sizeCurve;      // quadratics of the fraction of its life gone
    PaddedQuadratic alphaCurve;
    Mat3 rotation;
    Vec4 pos;
    Vec4 prevPos;                   // last frame's; a fixed trail segment's far end
    Vec4 velocity;
    VelocityStep velocityStep;      // how the velocity changes
    Vec4 spin;
    f32 spinDrag;
    Oscillator* oscillator;         // moves it with what it lies on (a ripple's liquid)
    ObjectCallback* endCallbacks;   // called with OBJECT_NOTIFY_EFFECT_ENDED
    u8 reserved2[4];
    // The kinds' own fields.
    union {
        Vec4 cameraPoint;           // a collect flight's point on the screen
        Vec4 turnAxis;              // a key flight's
        struct {
            union {
                f32 radius;         // debris
                f32 tailTime;       // a spark: how far back along its velocity it reaches, in seconds
                s32 outlinePhase;   // a dashed outline's DashedOutlinePhase
                s32 anchor;         // a trail segment's TrailAnchor
                s32 bounces;        // a shard: clear, it ends where it hits
                PlacedObject* host; // a flash emitter: the object it goes around; a hit mark, a glint: the one it is on
                BaseObject* hitMarkObject; // a splatter: what the stain it leaves shows
                TriggeredEffect* trailEffect; // a trail emitter: the effect it triggers
            };
            union {
                f32 bounce;         // debris: the share of its speed kept
                f32 phase;          // a dashed outline: how far the dashes have run, 0 to 1 for one spacing
                f32 trailRate;      // a trail emitter: how often it triggers the effect, a second
                s32 flashesLeft;    // a flash emitter
                s32 facesCamera;    // a splatter: drawn with its up toward the camera
                s32 strikes;        // a shard: attacks what it hits
                Effect* anchorEffect; // a trail segment
            };
            union {
                f32 friction;       // debris
                f32 trailRemainder; // a trail emitter: the fraction of a trigger carried over
                s32 dashCount;      // a dashed outline, -1 until it is first drawn
                PlacedObject* anchorObject; // a trail segment
            };
            s32 startPointId;       // a dashed outline: the point its dashes are laid from
        };
    };
    union {
        const CollectFlightParams* params; // a collect flight
        s32 (*points)(void* source, s32 max, void* out); // a dashed outline: writes the outline's points
        f32 turnAngle;              // a key flight: the turn over its life
    };
    BaseObject* source;             // what a collect flight comes from, what a dashed outline is around, or what a
                                    // key flight starts at and replaces
};

// A point of a convex hull on the screen (ComputeProjectedHull).
struct HullPoint {
    Vec4 world;
    Vec4 screen;                    // x and y projected, z the depth
    f32 angle;                      // around the lowest point
};

typedef char check_CollectFlightParams[sizeof(CollectFlightParams) == 0x70 && __alignof__(CollectFlightParams) == 16 ? 1 : -1];
typedef char check_Effect[sizeof(Effect) == 0x140 ? 1 : -1];

EffectSystem* AcquireEffectSystem(World* world, s32 exclusive);
void InitEffectSystem(EffectSystem* self);
void SetEffectSystemBoundsMargin(EffectSystem* self, SpawnSettings* settings);
void UnregisterEffectSystem(EffectSystem* self);
void MoveEffectSystem(EffectSystem* self, f32 dt);
void UpdateEffectSystemBounds(void);
void UpdateEffectSystem(EffectSystem* self, f32 dt);
void CollideEffects(EffectSystem* self);
void DrawEffectSystem(EffectSystem* self, Camera* camera, FadedTransform* transform);
const EffectMethods* GetEffectMethods(u32 kind);
Effect* CreateEffect(s32 kind, EffectSystem* system);
void InitEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void RemoveEffect(Effect* self);
void CountEffectUse(Effect* self);
void ReleaseEffect(Effect* self);
void EndEffectInTarget(Effect* self, s32 inside);
void ShortenEffectLife(Effect* self, f32 newRemaining);
s32 HandleEffectContact(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal);
void MoveEffect(Effect* self, f32 dt);
void UpdateEffect(Effect* self, f32 dt);
s32 DrawEffectAt(Effect* self, Camera* cam, Vec4* pos, const Mat3* rot);
void DrawEffect(Effect* self, Camera* camera);
void AddEffectListener(Effect* effect, BaseObject* listener);
void AddEffectCallback(Effect* effect, NotificationFn fn, void* payload);
void RemoveEffectCallback(Effect* effect, NotificationFn fn, void* payload);
void InitDropletEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void EndDropletInTarget(Effect* self, s32 inside);
void InitBubbleEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void MoveBubbleEffect(Effect* self, f32 dt);
void EndBubbleOutsideTarget(Effect* self, s32 inside);
void InitRippleEffect(Effect* self, const Vec4* pos, f32 size, Collider* target);
void InitGrowingEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void InitShrinkingFallEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void InitDroppingEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void UpdateDroppingEffect(Effect* self, f32 dt);
void DrawDroppingEffect(Effect* self, Camera* camera);
void EndDroppingEffectInTarget(Effect* self, s32 inside);
void InitSparkEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void DrawSparkEffect(Effect* self, Camera* camera);
void InitScaledEffect(Effect* self, const Vec4* pos, f32 size, Collider* target);
void InitTrailSegment(Effect* self, const Vec4* pos, f32 width, Collider* target);
void ReleaseTrailSegment(Effect* self);
void SetTrailSegmentAnchor(Effect* self, s32 anchor, void* target);
void SplitTrailSegment(Effect* self);
void MoveTrailSegment(Effect* self, f32 dt);
void DrawTrailSegment(Effect* self, Camera* cam);
void OnTrailAnchorEnded(Effect* self, s32 kind, void* arg);
void InitBlastEffect(Effect* self, const Vec4* pos, f32 size, Collider* target);
void UpdateBlastEffect(Effect* self, f32 dt);
void InitSmokeEffect(Effect* self, const Vec4* pos, f32 size, Collider* target);
void InitWideTrailSegment(Effect* self, const Vec4* pos, f32 size, Collider* target);
void InitShortDropletEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void InitCollectFlightEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void MoveCollectFlightEffect(Effect* self, f32 dt);
void DrawCollectFlightEffect(Effect* self, Camera* cam);
void UpdateCollectFlightEffect(Effect* self, f32 dt);
void InitFlashEmitterEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void MoveFlashEmitterEffect(Effect* self, f32 dt);
void UpdateFlashEmitterEffect(Effect* self, f32 dt);
void DrawFlashEmitterEffect(Effect* self, Camera* camera);
void InitLongSparkEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void InitDashedOutlineEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void MoveDashedOutlineEffect(Effect* self, f32 dt);
void UpdateDashedOutlineEffect(Effect* self, f32 dt);
void DrawDashedOutlineEffect(Effect* self, Camera* cam);
void SetDashedOutlinePhase(Effect* self, s32 phase);
s32 CompareHullPointAngles(HullPoint* a, HullPoint* b);
s32 ComputeHullSeenFromCamera(Vec4* target, s32 count, HullPoint* pts);
s32 ComputeProjectedHull(const Mat4A* projection, s32 count, HullPoint* pts);
void ApplySplatterEffectSettings(Effect* self, SpawnSettings* settings);
void DrawSplatterEffect(Effect* self, Camera* camera);
void AttachHitMarkEffect(Effect* self, BaseObject* markObject, PlacedObject* other, Vec4* point, Vec4* normal,
                         Effect** out);
s32 HandleSplatterEffectContact(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal);
void UpdateHitMarkEffect(Effect* self, f32 dt);
void DrawHitMarkEffect(Effect* self, Camera* camera);
void ApplyTumblingEffectSettings(Effect* self, SpawnSettings* settings);
void MoveTumblingEffect(Effect* self, f32 dt);
s32 HandleTumblingEffectContact(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal);
s32 IsRayEffectObstacle(SpawnSettings* settings, Collider* other);
void ApplyRayEffectSettings(Effect* self, SpawnSettings* settings);
void ApplyShardEffectSettings(Effect* self, SpawnSettings* settings);
void DrawShardEffect(Effect* self, Camera* camera);
s32 HandleShardEffectContact(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal);
void ApplyDebrisEffectSettings(Effect* self, SpawnSettings* settings);
s32 HandleDebrisEffectContact(Effect* self, PlacedObject* other, Vec4* point, Vec4* normal);
void DrawDebrisEffect(Effect* self, Camera* camera);
void InitGlintEffect(Effect* self, const Vec4* pos, f32 scale, Collider* target);
void DrawGlintEffect(Effect* self, Camera* cam);
void InitKeyFlightEffect(Effect* self, const Vec4* pos, f32 size, Collider* target);
void StartKeyFlightEffect(Effect* self);
void MoveKeyFlightEffect(Effect* self, f32 dt);
void UpdateKeyFlightEffect(Effect* self, f32 dt);
void DrawKeyFlightEffect(Effect* self, Camera* camera);
void ApplyTrailEmitterEffectSettings(Effect* self, SpawnSettings* settings);
void UpdateTrailEmitterEffect(Effect* self, f32 dt);

extern PaddedQuadratic g_defaultEffectAlphaCurve;
extern f32 g_liquidHitDuration;
extern f32 g_liquidHitBlend;
extern f32 g_liquidHitRippleScale;
extern f32 g_effectMinReboundSpeed;
extern f32 g_effectWeakReboundLife;
extern PaddedQuadratic g_scaledEffectSizeCurve;
extern PaddedQuadratic g_trailSegmentAlphaCurve;
extern PaddedQuadratic g_trailSegmentSizeCurve;
extern PaddedQuadratic g_blastEffectSizeCurve;
extern PaddedQuadratic g_blastEffectAlphaCurve;
extern PaddedQuadratic g_smokeEffectAlphaCurve;
extern Vec4 g_smokeEffectAcceleration;
extern PaddedQuadratic g_wideTrailAlphaCurve;
extern PaddedQuadratic g_wideTrailSizeCurve;
extern f32 g_collectFlightLife;
extern PaddedQuadratic g_dashedOutlineFadeInSpeedCurve;
extern PaddedQuadratic g_dashedOutlineSpeedCurve;
extern PaddedQuadratic g_dashedOutlineFadeInHeightCurve;
extern PaddedQuadratic g_dashedOutlineHeightCurve;
extern PaddedQuadratic g_dashScaleDistanceCurve;
extern ValueRange g_dashScaleDistanceRange;
extern PaddedQuadratic g_dashAlphaDistanceCurve;
extern ValueRange g_dashAlphaDistanceRange;
extern PaddedQuadratic g_dashCountCurve;
extern ValueRange g_dashCountRange;
extern PaddedQuadratic g_dashedOutlineFadeInAlphaCurve;
extern PaddedQuadratic g_dashedOutlineFadeOutAlphaCurve;
extern s32 g_splatterIgnoredClasses[];
extern PaddedQuadratic g_tumbleSpinCurve;
extern ValueRange g_tumbleSpinRange;
extern f32 g_tumbleForwardDrag;
extern f32 g_tumbleForwardSpeed;
extern ValueRange g_debrisLifeScaleRange;
extern PaddedQuadratic g_debrisSpinSpeedCurve;
extern PaddedQuadratic g_glintAlphaCurve;
extern PaddedQuadratic g_glintSizeCurve;
extern PaddedQuadratic g_glintRollCurve;
extern PaddedQuadratic g_glintDistanceSizeCurve;
extern ValueRange g_glintDistanceSizeRange;
extern PaddedQuadratic g_glintDistanceAlphaCurve;
extern ValueRange g_glintDistanceAlphaRange;

#endif
