// SPDX-License-Identifier: CC0-1.0
// The collectibles: things Sly picks up by reaching them. A Collectible is collected, and leaves the
// world, when the player's reach touches it. A PersistentCollectible also stays collected, by a bit of
// the flag table. The levels place only the third class, the ClueBottle, which the saved game remembers.
#ifndef COLLECTIBLE_H
#define COLLECTIBLE_H

#include "physics/collider.h"
#include "effects/effect.h"
#include "objects/object_link.h"
#include "math/value_range.h"

struct BaseObject;
struct BodyContact;
struct BufferedStream;
struct Camera;
struct FadedTransform;
struct KeyLock;
struct ObjectEvent;
struct Padlock;
struct Animation;       // animation.h
struct TriggeredEffect;    // triggered_effect.h
struct TransformObject; // transform_object.h
struct Collectible;

// What the activation-state method (CollectibleDescriptor::getActivationState) returns.
enum CollectibleActivationState {
    COLLECTIBLE_DETACHED = 0,   // out of the world: collected, or never there
    COLLECTIBLE_ACTIVE = 1,
    COLLECTIBLE_INACTIVE = 2,
};

typedef s32 (*CollectibleStateFn)(Collectible* self);
typedef void (*CollectibleFn)(Collectible* self);

struct CollectibleDescriptor {
    ClassHead head;
    u32 flags;
    s32 size;
    OBJECT_DESCRIPTOR_SLOTS
    PLACED_OBJECT_DESCRIPTOR_SLOTS
    COLLIDER_DESCRIPTOR_SLOTS
    CollectibleStateFn getActivationState; // a CollectibleActivationState
    CollectibleFn collect;
    CollectibleFn playCollectEffect;
    void* reservedSlot;             // unused
};

#define COLLECTIBLE_ANIMATION_ID_CAPACITY 4
#define COLLECTIBLE_ANIMATION_CAPACITY 4

struct Collectible : Collider {
    f32 reachBonus;         // added to the player's pickup reach; 100 by default
    s32 activated;          // clear, it cannot be collected; set by default
    s32 hasScreenFade;      // unused: one of its collect animations fades the screen
    s32 animationIdCount;
    s32 animationIds[COLLECTIBLE_ANIMATION_ID_CAPACITY]; // collect animations outside it, by object id
    s32 animationCount;
    Animation* animations[COLLECTIBLE_ANIMATION_CAPACITY]; // its collect animations: its children of an
                                                           // animation class and those of animationIds
    TriggeredEffect* collectEffect; // the triggered effect, or group of them, played when it is collected
    s32 animationEnded[COLLECTIBLE_ANIMATION_CAPACITY]; // unused: which collect animations have ended
    s32 playerAnimationEnded; // unused: the player's state animation has ended
    s32 reachTouched;       // the player's reach object touched it since the last update

    const CollectibleDescriptor* descriptor() const { return (const CollectibleDescriptor*)desc; }
};

typedef char check_Collectible[sizeof(Collectible) == 0x5A0 ? 1 : -1];
typedef char check_CollectibleDescriptor[sizeof(CollectibleDescriptor) == 0x140 ? 1 : -1];

struct PersistentCollectible : Collectible {
    s32 flagIndex;          // its flag-table bit: collected
};

typedef char check_PersistentCollectible[sizeof(PersistentCollectible) == 0x5B0 ? 1 : -1];

struct ClueBottle : Collectible {
    s32 bottleNumber;       // its bit in LevelProgress::clueBottleBits
    f32 cycleTime;          // the time into the bob's cycle
    f32 halfCycle;          // the time the bob takes one way through its keyframes
    s32 keyframeCount;
    TransformObject** keyframes; // the poses it bobs through, from the first to the last and back
    f32 spinSpeed;
    f32 spinAngle;          // about the vertical
    PlacedObject* flyingModel; // what flies to the bottle counter when it is collected
};

typedef char check_ClueBottle[sizeof(ClueBottle) == 0x5C0 ? 1 : -1];

void InitCollectible(Collectible* self);
void LoadCollectible(Collectible* self, BufferedStream* stream);
void PostLoadCollectible(Collectible* self);
void StartCollectible(Collectible* self);
void UpdateCollectible(Collectible* self, f32 dt);
void CollectCollectible(Collectible* self);
void PlayCollectEffect(Collectible* self);
s32 GetCollectibleActivationState(Collectible* self);
void AddCollectibleAnimationId(Collectible* self, s32 id);
void HandleCollectibleNotification(Collectible* self, s32 kind, void* arg);
s32 TestCollectibleIgnoresContact(Collectible* self, BaseObject* other);
void HandleCollectibleContact(Collectible* self, BodyContact* contact, s32 end);
void InitPersistentCollectible(PersistentCollectible* self);
void CopyPersistentCollectible(PersistentCollectible* self, PersistentCollectible* src);
s32 GetPersistentCollectibleActivationState(PersistentCollectible* self);
void CollectPersistentCollectible(PersistentCollectible* self);
void LoadPadlock(Padlock* self, BufferedStream* stream);
void StartPadlock(Padlock* self);
void LoadKeyLock(KeyLock* self, BufferedStream* stream);
void StartKeyLock(KeyLock* self);
void SetKeyLockNumber(KeyLock* self, u32 number);
void AddKeyLockPadlockId(KeyLock* self, s32 id);
void TryKeyLock(KeyLock* self);
void InitClueBottle(ClueBottle* self);
void LoadClueBottle(ClueBottle* self, BufferedStream* stream);
void CopyClueBottle(ClueBottle* self, ClueBottle* src);
void StartClueBottle(ClueBottle* self);
void UpdateClueBottle(ClueBottle* self, f32 dt);
void RecordClueBottleFound(ClueBottle* self);
void CollectClueBottle(ClueBottle* self);
void TakeClueBottle(ClueBottle* self);
void MarkClueBottleFound(ClueBottle* self);
void GetClueBottleFound(ClueBottle* self, s32* found);
void ApplyClueBottlePendingImpulse(ClueBottle* self, s32 parentMoved);
s32 HandleClueBottleObjectEvent(ClueBottle* self, ObjectEvent* event);
void DrawClueBottleTree(ClueBottle* self, Camera* camera, FadedTransform* transformIn);
void CollectAllClueBottles(s32 arg);
void SetVaultRewards(s32 value);
s32 IsLastVaultLocked(s32 reward);
void UnlockEpisode(s32 index);
void UnlockAllLevels(s32 arg);

extern f32 g_collectiblePushSpeed;
extern f32 g_collectibleLiftSpeed;
extern ObjectLink g_padlockLoadLinks[];
extern ObjectLink g_padlockStartLinks[];
extern ObjectLink g_keyLockLoadLinks[];
extern ObjectLink g_clueBottleLinks[];
extern ValueRange g_clueBottleSpinRange;
extern ValueRange g_clueBottleBobJitterRange;
extern f32 g_clueBottleMagnetRadius;
extern CollectFlightParams g_clueBottleEffectParams;

#endif
