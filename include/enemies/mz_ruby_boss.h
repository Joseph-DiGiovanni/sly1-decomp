// SPDX-License-Identifier: CC0-1.0
// Mz. Ruby, the boss of Vicious Voodoo, and the dodge collider that judges Sly's answers to her notes
// (mz_ruby_boss.cpp). Her timelines are in mz_ruby_timeline.h.
#ifndef MZ_RUBY_BOSS_H
#define MZ_RUBY_BOSS_H

#include "enemies/agent.h"
#include "enemies/mz_ruby_timeline.h"
#include "objects/object_link.h"
#include "math/quadratic_curve.h"
#include "effects/ring_params.h"

struct AnimationPlayer;
struct BufferedStream;
struct Camera;
struct DeferredRequest;
struct FadedTransform;
struct HitRequest;
struct Mat3;
struct MzRubyTimelineEntry;
struct ObjectNotice;
struct PadRecord;
struct PlacedObject;
struct Player;
struct Vec4;
struct Animation;          // animation.h
struct MzRubyDodgeCollider;
struct MzRubyTimeline;     // mz_ruby_timeline.h
struct ObjectPool;         // object_pool.h
struct PlayerCommandQueue; // player_command_queue.h
struct RingAnchor;         // ring_params.h
struct StateGraph;         // state_graph.h
struct StateWalker;        // state_walker.h
struct TransformObject;    // transform_object.h

// The notes Mz. Ruby casts, each named for the button that answers it.
enum MzRubyNote {
    MZ_RUBY_NOTE_SQUARE = 0,            // Sly dodges right
    MZ_RUBY_NOTE_TRIANGLE = 1,          // ducks
    MZ_RUBY_NOTE_CIRCLE = 2,            // dodges left
    MZ_RUBY_NOTE_CROSS = 3,             // jumps, off his mount or to the next spire
    MZ_RUBY_NOTE_COUNT
};

// MzRubyBoss::slamGate: her tail slams fall on the beat.
enum MzRubySlamGate {
    MZ_RUBY_SLAM_GATE_CLOSED = 0,
    MZ_RUBY_SLAM_GATE_WAITING = 1,      // for the next beat
    MZ_RUBY_SLAM_GATE_OPEN = 2,
};

// A clip that Mz. Ruby's clock keeps on the beat.
struct BeatSyncedPlayer {
    AnimationPlayer* player;
    s32 beats;              // how many beats one loop of its clip lasts
};

// Mz. Ruby, the boss of Vicious Voodoo. Her fight is set to music: a beat clock runs with it, and her
// timelines (mz_ruby_timeline.h) lay out on its beats the notes she casts at Sly, who dodges each with
// its button. Each round of notes ends in a stage where she slams her tail down and can be hit
// (MZ_RUBY_STAGE_KEY_*, level_data_ids.h).
struct MzRubyBoss : Agent {
    Animation* noteClips[MZ_RUBY_NOTE_COUNT]; // she casts each note with, by MzRubyNote
    Animation* castClip;    // that of the note due, until she casts it
    ObjectPool* notePools[MZ_RUBY_NOTE_COUNT]; // the projectiles of each note, by MzRubyNote
    MzRubyTimeline* pendingTimeline; // starts with the next section of the music
    MzRubyTimeline* timeline; // the timeline that runs
    MzRubyDodgeCollider* dodgeCollider;
    s32 castNote;           // the MzRubyNote she casts
    f32 castTime;           // when it was due
    BaseObject* standPoint; // the place the level's script gives her to stand at
    s32 callShown;          // unused
    StateGraph* walkerGraph;
    StateWalker* walker;    // the stage of the fight
    u8 reserved1[4];
    s32 tempo;              // in beats a minute
    s32 responseDelayBeats; // from a note cast to its answer
    f32 responseDelaySeconds;
    s32 syncedPlayerCount;
    BeatSyncedPlayer* syncedPlayers; // the clips kept on the beat
    s32 bar;                // the bars since the music's section began
    s32 beat;               // the beats since then
    s32 beatInBar;          // 0 to 3
    f32 barPosition;        // the time in the bar, in beats
    f32 lastBeatTime;
    f32 nextBeatTime;
    f32 beatLength;         // in seconds
    f32 pendingBeatLength;  // that of the tempo set, taken at the next bar
    u8 reserved2[4];
    s32 slamGate;           // MzRubySlamGate
    s32 ringAnchorCount;
    RingAnchor* ringAnchors; // the parts of her the burn ring goes around
};

// A note that Sly must answer (MzRubyDodgeCollider::entries).
struct MzRubyExpectedPress {
    s32 note;               // MzRubyNote
    f32 beat;               // when, in beats since her music's section began
};

// The dodge collider that Mz. Ruby's fight puts in Sly's place while he rides and answers her notes:
// it judges each press against the beat and plays the dodge (JudgeMzRubyDodgeInput).
#define MZ_RUBY_EXPECTED_PRESS_CAPACITY 8
struct MzRubyDodgeCollider : Controllable {
    StateGraph* walkerGraph;
    StateWalker* walker;    // plays the dodges (MZ_RUBY_DODGE_KEY_*)
    TransformObject* noteTargets[MZ_RUBY_NOTE_COUNT]; // where each note flies to, by MzRubyNote
    PlayerCommandQueue* commandQueue; // what Sly does after the jump of a Cross note
    s32 nextEntry;          // the press expected next
    s32 entryCount;
    MzRubyExpectedPress entries[MZ_RUBY_EXPECTED_PRESS_CAPACITY];
    f32 pressBeat;          // when Sly last pressed in time, in beats
    s32 pressedNote;        // the MzRubyNote he pressed
    TransformObject* frameAnchor; // where Sly is held: on Chumley's back, or on a spire
    s32 judging;            // set while Sly may answer
    f32 timingWindowBeats;  // the width of the window around a note's beat
    s32 charmSpent;         // set once a lucky charm has taken a note, until the answer ends
    MzRubyBoss* boss;
};

typedef char check_MzRubyBoss[sizeof(MzRubyBoss) == 0xCA0 ? 1 : -1];
typedef char check_MzRubyDodgeCollider[sizeof(MzRubyDodgeCollider) == 0x690 ? 1 : -1];

void InitMzRubyDodgeCollider(MzRubyDodgeCollider* self);
void LoadMzRubyDodgeCollider(MzRubyDodgeCollider* self, BufferedStream* stream);
void CopyPlayerDataToMzRubyDodgeCollider(MzRubyDodgeCollider* self);
void StartMzRubyDodgeCollider(MzRubyDodgeCollider* self);
void HandleMzRubyDodgeColliderActivation(MzRubyDodgeCollider* self, s32 active);
void KnockBackFromMissedNote(PlacedObject* dodgeCollider, Player* player);
void JudgeMzRubyDodgeInput(MzRubyDodgeCollider* self, PadRecord* pad, f32 dt);
s32 IsMzRubyDodgeColliderImmuneToHit(MzRubyDodgeCollider* self);
void AppendMzRubyExpectedPress(MzRubyDodgeCollider* self, const MzRubyExpectedPress* press);
s32 ApplyHitToMzRubyDodgeCollider(MzRubyDodgeCollider* self, HitRequest* hit);
void GetMzRubyDodgeColliderPositionAhead(MzRubyDodgeCollider* self, f32 t, Vec4* pos, Vec4* vel);
void GetMzRubyDodgeColliderRotationAhead(MzRubyDodgeCollider* self, f32 t, Mat3* rot, Vec4* spin);
void InitMzRubyBoss(MzRubyBoss* self);
void LoadMzRubyBoss(MzRubyBoss* self, BufferedStream* stream);
void StartMzRubyBoss(MzRubyBoss* self);
void UnregisterMzRubyBoss(MzRubyBoss* self);
void RegisterMzRubyBoss(MzRubyBoss* self);
s32 CanMzRubyBossAttackTarget(MzRubyBoss* self);
s32 CanMzRubyBossSeeTarget(MzRubyBoss* self);
void DrawMzRubyBossBurnRing(DeferredRequest* request);
void DrawMzRubyBossTree(MzRubyBoss* self, Camera* camera, FadedTransform* transform);
void DrawMzRubyBoss(MzRubyBoss* self, Camera* camera, FadedTransform* transform);
void LeaveMzRubyBossState(MzRubyBoss* self, s32 nextState);
void SkipMzRubyBossFirstRound(MzRubyBoss* self);
void EnterMzRubyBossState(MzRubyBoss* self, s32 previousState, Animation* clip);
void ScheduleMzRubyBossNote(MzRubyBoss* self, MzRubyTimelineEntry* entry);
void HandleMzRubyBossNotification(MzRubyBoss* self, s32 kind, ObjectNotice* notice);
void SyncMzRubyBossPlayersToBeat(MzRubyBoss* self);
void UpdateMzRubyBoss(MzRubyBoss* self, f32 dt);
void ShowMzRubyBossGauge(MzRubyBoss* self);
void UpdateMzRubyBossGoal(MzRubyBoss* self, s32 onEntry);
void UpdateMzRubyBossState(MzRubyBoss* self);
void SetMzRubyBossPendingTimeline(MzRubyBoss* self, MzRubyTimeline* timeline);
void EndMzRubyBossTimeline(MzRubyBoss* self);
void SetMzRubyBossTempo(MzRubyBoss* self, s32 tempo);
void SetMzRubyBossResponseDelay(MzRubyBoss* self, s32 beats);
void AddMzRubyBossSyncedPlayer(MzRubyBoss* self, AnimationPlayer* player, s32 beats);
void RemoveMzRubyBossSyncedPlayer(MzRubyBoss* self, AnimationPlayer* player);
void InitMzRubyTimeline(MzRubyTimeline* self);
void StartMzRubyTimeline(MzRubyTimeline* self);
void RestartMzRubyTimeline(MzRubyTimeline* self);
void EndMzRubyTimeline(MzRubyTimeline* self);
void RunDueMzRubyTimelineEntries(MzRubyTimeline* self);
void RunMzRubyTimelineEntry(MzRubyTimeline* self, MzRubyTimelineEntry* entry);
MzRubyTimelineEntry* AppendMzRubyTimelineEntry(MzRubyTimeline* self, s32 kind, s32 bar, f32 beat);
void AppendMzRubyTimelineNote(MzRubyTimeline* self, s32 bar, f32 beat, s32 note);
void AppendMzRubyTimelineScriptEvent(MzRubyTimeline* self, s32 bar, f32 beat, s32 value);
void AppendMzRubyTimelineResponseStart(MzRubyTimeline* self, s32 bar, f32 beat);
void AppendMzRubyTimelineResponseEnd(MzRubyTimeline* self, s32 bar, f32 beat);
void AppendMzRubyTimelineCallStart(MzRubyTimeline* self, s32 bar, f32 beat);
void AppendMzRubyTimelineCallEnd(MzRubyTimeline* self, s32 bar, f32 beat);

extern MzRubyTimelineEntry g_mzRubyDroppedTimelineEntry;
extern f32 g_mzRubyTimingWindowRange[];
extern PaddedQuadratic g_mzRubyTimingWindowCurve;
extern ObjectLink g_mzRubyDodgeColliderLoadLinks[];
extern ObjectLink g_mzRubyDodgeColliderStartLinks[];
extern f32 g_mzRubyKnockbackSpeed;
extern f32 g_mzRubyKnockbackLift;
extern s32 g_mzRubyDodgeStates[MZ_RUBY_NOTE_COUNT];
extern s32 g_mzRubyDodgeSounds[MZ_RUBY_NOTE_COUNT];
extern s32 g_mzRubyBossNoteClipIds[MZ_RUBY_NOTE_COUNT];
extern ObjectLink g_mzRubyBossStartLinks[];
extern RingAnchor g_mzRubyBossRingAnchors[];
extern s32 g_mzRubyMusicSyncState;
extern s32 g_mzRubyPendingMusicSection;
extern s32 g_mzRubyMusicParams[4];

#endif
