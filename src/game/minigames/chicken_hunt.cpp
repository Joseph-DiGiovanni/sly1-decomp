// SPDX-License-Identifier: CC0-1.0
// Down Home Cooking's chicken hunt: the chickens (Chicken) and the bomb roosters (BombRooster), agents
// that share a list in the world, and the manager that lets them out and counts the whacked ones
// (ChickenHuntManager).
#include "common.h"
#include "minigames/chicken_hunt.h"
#include "math/heading_direction.h"
#include "world/world.h"
#include "characters/agent.h"
#include "system/linked_list.h"
#include "math/math_helpers.h"
#include "objects/point_graph_object.h"
#include "objects/object_motion.h"
#include "math/scalar_math.h"
#include "objects/class_id.h"
#include "system/game_clock.h"
#include "characters/hit_kind.h"
#include "math/tuning_blend.h"
#include "world/game_progress.h"
#include "ui/screen_element.h"
#include "objects/object_link.h"
#include "objects/object_pool.h"
#include "characters/hit_request.h"
#include "objects/object_event.h"
#include "system/list_walk.h"
#include "vu0.h"
#include "system/scope_marker.h"
#include "objects/object_finder.h"
#include "camera/camera.h"
#include "physics/collider.h"
#include "world/transform_object.h"
#include "player/explosive_hat.h"
#include "objects/placed_object.h"
#include "animation/animation.h"
#include "objects/object_class.h"
#include "objects/navmesh.h"
#include "world/difficulty.h"
#include "animation/state_machine.h"
#include "player/controllable.h"
#include "ui/element_stack.h"
#include "math/vector_math.h"
#include "script/world_builtins.h"
#include "world/global_tables.h"
#include "render/render_frame.h"
#include "characters/agent_state.h"
#include "math/math_constants.h"
#include "libm.h"
#include "world/level_data_ids.h"

// The number of the next chicken to start, set back to 0 as one is set up.
static s32 g_chickenCounter;

void RegisterChickenHuntAgent(ChickenHuntAgent* self)
{
    RegisterAgent(self);
    AppendToList(&self->world->chickenHuntAgents, self);
}

void UnregisterChickenHuntAgent(ChickenHuntAgent* self)
{
    UnregisterAgent(self);
    RemoveFromList(&self->world->chickenHuntAgents, self);
}

// Copies another agent, but keeps its own place in the world's list.
void CopyChickenHuntAgent(ChickenHuntAgent* self, ChickenHuntAgent* source)
{
    AgentListLink ownLink = self->listLink;
    CopyAgent(self, source);
    self->listLink = ownLink;
}

// Bug: an object pool starts each copy before it sets up the next, so all its copies get the number 0 and
// choose their way in the same frames.
void InitChicken(Chicken* self)
{
    InitAgent(self);
    self->countValue = 1;
    g_chickenCounter = 0;
}

void StartChicken(Chicken* self)
{
    StartAgent(self);
    self->number = g_chickenCounter++;
}

// Sets a direction to the horizontal unit vector at a heading.
void SetHeadingDirection(f32 heading, HeadingDirection* out)
{
    ComputeSinCos(heading, &out->y, &out->x);
    out->z = 0.0f;
}

#define CHICKEN_FLEE_HEADINGS 16                // the headings a fleeing chicken tries
#define CHICKEN_FLEE_HEADING_STEP (TWO_PI / CHICKEN_FLEE_HEADINGS)
#define CHICKEN_FLEE_PROBE_DISTANCE 3000.0f     // how far ahead it looks along each
#define CHICKEN_FLEE_LOOKAHEAD 3.0f             // how many seconds of the others' motion it keeps clear of
#define CHICKEN_SEE_FACING_COS 0.3f             // the cosine within which Sly must be heading toward it
#define CHICKEN_HUNT_MAX_BOMB_ROOSTERS 2        // roosters out at once
#define CHICKEN_HUNT_GATHER_MAX 32              // the most bomb roosters the end of the hunt blows up

static ChickenHuntManager* g_chickenHuntManager;    // the level's

s32 g_chickenGoalPeriod = 4;        // the frames between two choices of a fleeing chicken's way
f32 g_chickenNearRadius = 900.0f;
f32 g_chickenFarRadius = 1200.0f;
ObjectLink g_chickenHuntManagerLinks[] = {
    { OBJECT_LINK_SEARCH_WORLD | OBJECT_LINK_NO_START, BOMB_ROOSTER_POOL_ID,
      offsetof(ChickenHuntManager, bombRoosterPool) },
    { OBJECT_LINK_SEARCH_WORLD | OBJECT_LINK_NO_START, CHICKEN_POOL_ID, offsetof(ChickenHuntManager, chickenPool) },
    { OBJECT_LINK_SEARCH_WORLD, CHICKEN_HUNT_STAGE_GRAPH_ID, offsetof(ChickenHuntManager, stageGraph) },
};

// Returns how near a chicken that runs to probe comes to the path of another over the next seconds.
static inline f32 MeasureChickenPathGap(Chicken* self, Vec4* probe, Collider* other)
{
    typedef Vu0::Vec Vec;
    Vec4 pathEnd;
    Vec from = Vec::Of(other->worldPos);
    Vec seconds = Vec::Scalar(CHICKEN_FLEE_LOOKAHEAD);
    Vec velocity = Vec::Of(other->velocity);
    Vu0::Q(pathEnd) = Vu0::MulAddX(from, velocity, seconds).q;
    f32 closestParams[2];
    Vec4 direction;
    f32 gap;
    FindClosestPointsOnSegments(&self->worldPos, probe, &other->worldPos, &pathEnd, closestParams, &gap, &direction);
    return gap;
}

// Returns 1 for paths that touch down to 0 for paths a clear distance apart.
static inline f32 GetPathNearness(f32 gap, f32 clearGap)
{
    return 1.0f - ClampBetween(gap / clearGap, 0.0f, 1.0f);
}

// Picks where a chicken flees to. Once every g_chickenGoalPeriod frames, its number deciding which, it tries
// headings all around it. The edge of the path graph's area close ahead, Sly's path over the next seconds, the path
// of another chicken or rooster and the turn itself all cost; it takes the cheapest.
void UpdateChickenFleeGoal(Chicken* self, s32 onEntry)
{
    typedef Vu0::Vec Vec;
    switch (self->state) {
    case AGENT_STATE_CHASE:
    case AGENT_STATE_FACE_TARGET:
        if (g_frameCount % g_chickenGoalPeriod == self->number % g_chickenGoalPeriod) {
            f32 step = CHICKEN_FLEE_HEADING_STEP;
            f32 bestScore = F32_MAX;
            f32 angle = self->heading;
            f32 clearFraction;
            Vec4 bestProbe;
            Vec4 probe;
            HeadingDirection dir;
            for (s32 i = 0; i < CHICKEN_FLEE_HEADINGS; i++) {
                SetHeadingDirection(angle, &dir);
                Vu0::Set(probe, Vu0::MulAddX(Vec::Of(self->worldPos), Vec::Of(dir),
                                             Vec::Scalar(CHICKEN_FLEE_PROBE_DISTANCE)).q);
                f32 score = 0.0f;
                // Leaving the area in the first three quarters of the way costs up to 4, the sooner the more.
                if (self->pathGraph) {
                    ColliderSpan spans[8];
                    ScopeMarker scope;
                    s32 spanCount = CollectSegmentSpansInPlaneTree(self->pathGraph->graph.planes, &self->worldPos,
                                                                   &probe, ARRAY_COUNT(spans), spans);
                    // The spans are the parts of the way inside the area. The way is clear to where the first
                    // ends or, when there is only one and the chicken stands outside it, to where it starts.
                    // Bug: a way that never leaves the area does not set clearFraction. It keeps the value of the
                    // heading tried before, and at the first heading a stray one.
                    switch (spanCount) {
                    case 0:
                        clearFraction = 1.0f;
                        break;
                    case 1:
                        if (spans[0].time[0] == 0.0f && spans[0].time[1] == 1.0f) {
                            break;
                        }
                        if (spans[0].time[0] != 0.0f) {
                            clearFraction = spans[0].time[0];
                            break;
                        }
                        // fall through
                    default:
                        clearFraction = spans[0].time[1];
                        break;
                    }
                    score += ClampBetween((0.75f - clearFraction) * (1.0f / 0.75f), 0.0f, 1.0f) * 4.0f;
                }
                // Coming near the path of its target costs up to 3, and near that of each other chicken or rooster up
                // to a half.
                Collider* target = (Collider*)self->descriptor()->selectTarget(self);
                if (target) {
                    score += GetPathNearness(MeasureChickenPathGap(self, &probe, target),
                                             (target->outerRadius + self->outerRadius) * 5.0f) * 3.0f;
                }
                for (ChickenHuntAgent* other = (ChickenHuntAgent*)self->world->chickenHuntAgents.head; other;
                     other = other->listLink.next) {
                    if (other != self) {
                        score += GetPathNearness(MeasureChickenPathGap(self, &probe, other),
                                                 2.0f * (other->outerRadius + self->outerRadius)) * 0.5f;
                    }
                }
                // Turning costs up to 2.
                score += 2.0f * fabsf(WrapAngle(angle - self->heading) * INV_PI);
                if (score < bestScore) {
                    bestScore = score;
                    bestProbe = probe;
                }
                angle = WrapAngle(angle + step);
            }
            SetAgentGoalPoint(self, &bestProbe);
        }
        break;
    case AGENT_STATE_RETURN:
        if (onEntry != 0) {
            SetAgentGoalPoint(self, &self->worldPos);
        }
        break;
    default:
        UpdateAgentGoal(self, onEntry);
        break;
    }
}

// A chicken notices Sly when he heads toward it from nearby, and forgets him only once he is farther
// away.
// The direction of v at length 1, or the x axis for a v of almost no length.
static inline Vu0::Vec GetDirectionOrX(const Vu0::Vec& v)
{
    return Vu0::NormalizeOr(v, Vu0::Vec::Of(g_unitXVector));
}

s32 CanChickenSeeTarget(Chicken* self)
{
    if (IsPadSelectFlagHeld(self->world)) {
        return 0;
    }
    switch (self->state) {
    case AGENT_STATE_RETURN:
    case AGENT_STATE_DEFEATED:
    case AGENT_STATE_HURT:
        return 0;
    }
    PlacedObject* target = self->descriptor()->selectTarget(self);
    if (!target) {
        return 0;
    }
    Vu0::Vec toChicken = Vu0::Vec::Of(Vu0::Sub(Vu0::Q(self->worldPos), Vu0::Q(target->worldPos)));
    f32 distance = Vu0::ToFloat(Vu0::Length(toChicken));
    if (self->targetNear != 0) {
        if (distance > g_chickenFarRadius) {
            self->targetNear = 0;
        }
        return self->targetNear;
    }
    if (distance < g_chickenNearRadius) {
        if (Vu0::ToFloat(Vu0::Dot(GetDirectionOrX(Vu0::V(target->velocity)), GetDirectionOrX(toChicken)))
            > CHICKEN_SEE_FACING_COS) {
            self->targetNear = 1;
        }
    }
    return self->targetNear;
}

s32 HandleChickenObjectEvent(Chicken* self, ObjectEvent* event)
{
    if (self->state == AGENT_STATE_HURT || self->state == AGENT_STATE_DEFEATED) {
        return 1;
    }
    if (HandleAgentObjectEvent(self, event) == 0) {
        return 0;
    }
    self->targetNear = 0;
    return 1;
}

// Frees the spawn a chicken or a bomb rooster came out of.
template <class SpawnedAgent>
static inline void FreeAgentSpawn(SpawnedAgent* agent)
{
    if (agent->spawn != NULL) {
        agent->spawn->taken = 0;
        agent->spawn = NULL;
    }
}

void EnterChickenState(Chicken* self, s32 oldState, Animation* clip)
{
    EnterAgentState(self, oldState, clip);
    switch (self->state) {
    case AGENT_STATE_DEFEATED:
        CountWhackedChicken(g_chickenHuntManager, self);
        FreeAgentSpawn(self);
        break;
    case AGENT_STATE_CHASE:
        FreeAgentSpawn(self);
        SetAnimationPlayerSpeed(self->statePlayer, g_chickenHuntManager->chickenClipSpeed);
        break;
    }
}

// A bomb rooster that touches Sly knocks him back and blows up. Until it has blown up, it also sets off every
// other one it touches.
s32 ChooseBombRoosterState(BombRooster* self)
{
    s32 next = ChooseAgentState(self);
    if (next == AGENT_STATE_DEFEATED) {
        return next;
    }
    HitRequest hit;
    Controllable* player = GetActiveControllable();
    if (player && AreCollidersTouching(self, player)) {
        InitHitRequest(&hit, HIT_KIND_KNOCKBACK, self);
        next = AGENT_STATE_DEFEATED;
        player->descriptor()->applyHit(player, &hit);
    }
    SimpleListWalk<ChickenHuntAgent> walk;
    for (ChickenHuntAgent* other = walk.First(&self->world->chickenHuntAgents); other;
         other = walk.Next(other->listLink.next)) {
        if (other != self && IsObjectOfKind(other, CLASS_BOMB_ROOSTER_AGENT) && AreCollidersTouching(self, other)) {
            ChangeAgentState(other, AGENT_STATE_DEFEATED, NULL);
        }
    }
    return next;
}

// A bomb rooster always goes for Sly.
s32 CanBombRoosterSeeTarget(BombRooster* self)
{
    if (IsPadSelectFlagHeld(self->world)) {
        return 0;
    }
    if (self->state == AGENT_STATE_DEFEATED || self->state == AGENT_STATE_HURT) {
        return 0;
    }
    return 1;
}

// A bomb rooster that Sly hits blows up in his face and knocks him back.
s32 HandleBombRoosterObjectEvent(BombRooster* self, ObjectEvent* event)
{
    if (self->state == AGENT_STATE_HURT || self->state == AGENT_STATE_DEFEATED) {
        return 1;
    }
    if (HandleAgentObjectEvent(self, event) == 0) {
        return 0;
    }
    Controllable* player = GetActiveControllable();
    if (event->source == player) {
        HitControllable(player, HIT_KIND_KNOCKBACK, self);
    }
    return 1;
}

void EnterBombRoosterState(BombRooster* self, s32 oldState, Animation* clip)
{
    EnterAgentState(self, oldState, clip);
    switch (self->state) {
    case AGENT_STATE_DEFEATED:
        RemoveBombRooster(g_chickenHuntManager, self);
        FreeAgentSpawn(self);
        break;
    case AGENT_STATE_CHASE:
        FreeAgentSpawn(self);
        SetAnimationPlayerSpeed(self->statePlayer, self->runSpeed);
        break;
    }
}

void InitChickenHuntManager(ChickenHuntManager* self)
{
    InitPlacedObject(self);
    self->chickenGoal = 50;
    self->timeLimit = 90.0f;
    ChickenHuntTuning tuning = {
        { 8.0f, 6.0f, { { 0.0f, 1.0f, 0.0f } } },
        { { 0.3f, 0.6f }, { 0.8f, 1.3f }, { { 0.0f, 1.0f, 0.0f } } },
        0.3f,
        { 3.5f, 5.0f },
        { 2.0f, 2.5f },
        { { 0.0f, 1.0f, 0.0f } },
        { 0.85f, 1.0f, { { 0.0f, 1.0f, 0.0f } } },
        { 0.8f, 1.0f, { { 0.0f, 1.0f, 0.0f } } },
    };
    self->tunings[0] = tuning;
    self->tunings[1] = tuning;
    self->tunings[1].roosterDelayFrom.Set(12.0f, 12.0f);
    self->tunings[1].roosterDelayTo.Set(12.0f, 12.0f);
    self->assistCurve.Set(0.0f, 1.0f, 0.0f);
    self->nextRoosterTime = TIME_NEVER;
    self->maxBombRoosters = CHICKEN_HUNT_MAX_BOMB_ROOSTERS;
    self->roostersStarted = 0;
    g_chickenHuntManager = self;
}

// Returns the share of the goal that has been whacked.
static inline f32 GetChickenHuntProgress(ChickenHuntManager* self)
{
    return ClampBetween((f32)self->chickensWhacked / (f32)self->chickenGoal, 0.0f, 1.0f);
}

// Finds what the hunt is played with and blends its tuning for the level's assist level.
void StartChickenHuntManager(ChickenHuntManager* self)
{
    StartPlacedObject(self);
    ResolveObjectLinks(self, ARRAY_COUNT(g_chickenHuntManagerLinks), g_chickenHuntManagerLinks);
    self->stageWalker = CreateStateWalker(self->stageGraph, NULL, CHICKEN_HUNT_STAGE_KEY_START, 0);
    GetStateWalkerCurrentKey(self->stageWalker, &self->lastStage);
    AddStateWalkerListener(self->stageWalker, self);
    for (s32 i = 0; i < self->spawnCount; i++) {
        ChickenHuntSpawn* spawn = &self->spawns[i];
        BaseObject* object = FindNearestObjectById(self->world, spawn->id, self);
        spawn->object = object;
        spawn->animation = (Animation*)FindDescendantById(object->world, CHICKEN_SPAWN_ANIMATION_ID, object);
        spawn->exitPoint = FindDescendantById(object->world, CHICKEN_SPAWN_EXIT_POINT_ID, object);
    }
    f32 assistWeight = g_unitRange.Limit(self->assistCurve.Eval(g_currentLevel->assistLevel));
    BlendTunings(&self->tuning, self->tunings, assistWeight);
    self->maxChickens = (s32)self->tuning.maxChickens.from;
    ComputeChickenHuntRates(self);
}

// Sets the hunt's rates by its progress. Once that passes roosterTrigger the first roosters come at once.
void ComputeChickenHuntRates(ChickenHuntManager* self)
{
    f32 progress = GetChickenHuntProgress(self);
    ChickenHuntTuning* tuning = &self->tuning;

    f32 chickenDelayMix = g_unitRange.Limit(tuning->chickenDelay.curve.Eval(progress));
    self->chickenDelay.Blend(1.0f - chickenDelayMix, tuning->chickenDelay.from, chickenDelayMix,
                             tuning->chickenDelay.to);

    f32 roosterDelayMix = g_unitRange.Limit(tuning->roosterDelayCurve.Eval(progress));
    self->roosterDelay.Blend(1.0f - roosterDelayMix, tuning->roosterDelayFrom, roosterDelayMix,
                             tuning->roosterDelayTo);

    self->roosterClipSpeed = Lerp(g_unitRange.Limit(tuning->roosterSpeed.curve.Eval(progress)),
                                 tuning->roosterSpeed.from, tuning->roosterSpeed.to);
    self->chickenClipSpeed = Lerp(g_unitRange.Limit(tuning->chickenSpeed.curve.Eval(progress)),
                                 tuning->chickenSpeed.from, tuning->chickenSpeed.to);
    self->maxChickens = (s32)Lerp(g_unitRange.Limit(tuning->maxChickens.curve.Eval(progress)),
                                  tuning->maxChickens.from, tuning->maxChickens.to);

    if (progress > tuning->roosterTrigger && self->roostersStarted == 0) {
        self->roostersStarted = 1;
        self->nextRoosterTime = g_gameClock.time;
    }
}

// Raises the assist level when the time runs out, by more the more chickens were left.
void RaiseAssistForChickenHuntFailure(ChickenHuntManager* self)
{
    f32 whackedShare = GetChickenHuntProgress(self);
    RaiseAssistForFailure(&g_assistController, 1.0f - whackedShare * 0.8f);
}

// The hunt's timer ran out: the hunt is lost, unless the last chicken was just whacked.
void EndChickenHuntOnTimeout(TimerElement* timer, s32 event)
{
    if (event != TIMER_EVENT_EXPIRED) {
        return;
    }
    s32 targetKey;
    s32 currentKey;
    GetStateWalkerTargetKey(g_chickenHuntManager->stageWalker, &targetKey);
    GetStateWalkerCurrentKey(g_chickenHuntManager->stageWalker, &currentKey);
    if (targetKey != CHICKEN_HUNT_STAGE_KEY_WON && currentKey != CHICKEN_HUNT_STAGE_KEY_WON) {
        SetStateWalkerTarget(g_chickenHuntManager->stageWalker, CHICKEN_HUNT_STAGE_KEY_TIMED_OUT);
        RaiseAssistForChickenHuntFailure(g_chickenHuntManager);
    }
}

void UpdateChickenHuntManager(ChickenHuntManager* self, f32 dt)
{
    s32 stage;
    UpdatePlacedObject(self, dt);
    GetStateWalkerCurrentKey(self->stageWalker, &stage);
    if (stage == CHICKEN_HUNT_STAGE_KEY_PLAYING) {
        if (self->nextRoosterTime < g_gameClock.time) {
            ReleaseBombRoosterPair(self);
        }
        if (self->nextChickenTime < g_gameClock.time) {
            ReleaseChickenAtRandomSpawn(self);
        }
        Controllable* player = GetActiveControllable();
        player->descriptor()->getHitPhase(player);  // the result is not used
    }
}

static inline void HideChickenHuntDisplays()
{
    g_minigameCountCaption.vt->hide(&g_minigameCountCaption);
    g_timerElement.vt->hide(&g_timerElement);
}

// Shows the count of chickens and the timer while playing, unless a menu or a fade covers the
// screen.
void ShowChickenHuntDisplays(ChickenHuntManager* self)
{
    s32 stage;
    GetStateWalkerCurrentKey(self->stageWalker, &stage);
    s32 visible = 0;
    if (stage == CHICKEN_HUNT_STAGE_KEY_PLAYING) {
        visible = AreMenusAndFadeClear();
    }
    if (visible) {
        g_minigameCountCaption.vt->show(&g_minigameCountCaption);
        g_timerElement.vt->show(&g_timerElement);
    } else {
        HideChickenHuntDisplays();
    }
}

// Returns the tuning that the level's tuning properties set.
ChickenHuntTuning* GetChickenHuntTuning(ChickenHuntManager* self)
{
    return &self->tunings[self->editedTuning];
}

// Bug: the capacity is not checked, so with more than CHICKEN_HUNT_SPAWN_CAPACITY spawns this writes past spawns.
void AddChickenHuntSpawn(ChickenHuntManager* self, s32 id)
{
    ChickenHuntSpawn* spawn = &self->spawns[self->spawnCount++];
    spawn->id = id;
}

// Plays the clip of a spawn that lets an agent out; the manager is told when it stops.
static inline void PlaySpawnAnimation(ChickenHuntManager* self, ChickenHuntSpawn* spawn)
{
    CreateAnimationPlayerForObject(spawn->animation, spawn->object, 0.0f, 1.0f, 0, &spawn->animationPlayer);
    AddAnimationPlayerListener(spawn->animationPlayer, self);
}

// Releases up to two bomb roosters, each from the free spawn farthest from Sly, and the second also
// far from the first. A spawn on screen comes before any other.
void ReleaseBombRoosterPair(ChickenHuntManager* self)
{
    Vec4 firstSpawnPos;

    for (s32 released = 0; released < CHICKEN_HUNT_MAX_BOMB_ROOSTERS; released++) {
        if (self->bombRoostersOut >= CHICKEN_HUNT_MAX_BOMB_ROOSTERS) {
            self->nextRoosterTime = TIME_NEVER;
            return;
        }
        ChoosePoolObject(self->bombRoosterPool);
        if (!self->bombRoosterPool->chosenObject) {
            return;
        }
        PlacedObject* player = GetActiveControllable();
        s32 best = -1;
        f32 bestDistance = 0.0f;
        // On screen first, then anywhere.
        for (s32 pass = 0; pass < 2; pass++) {
            for (s32 i = 0; i < self->spawnCount; i++) {
                ChickenHuntSpawn* candidate = &self->spawns[i];
                if (candidate->taken != 0 || candidate->animationPlayer) {
                    continue;
                }
                Vec4 pos;
                GetObjectWorldPosition(candidate->exitPoint, &pos);
                if (pass == 0) {
                    Vec4 screen;
                    ProjectPointToCamera(g_camera, &((PlacedObject*)candidate->object)->worldPos, &screen);
                    if (screen.x < -1.0f || screen.x > 1.0f || screen.y < -1.0f || screen.y > 1.0f) {
                        continue;
                    }
                }
                f32 distance = Vu0::Distance(player->worldPos, pos);
                if (released == 1) {
                    distance += Vu0::Distance(firstSpawnPos, pos);
                }
                if (distance > bestDistance) {
                    bestDistance = distance;
                    best = i;
                }
            }
            if (best >= 0) {
                break;
            }
        }
        if (best < 0) {
            return;
        }
        BombRooster* rooster = (BombRooster*)self->bombRoosterPool->chosenObject;
        ChickenHuntSpawn* spawn = &self->spawns[best];
        LaunchChosenPoolObject(self->bombRoosterPool, 0);
        Vec4 pos;
        Mat3 rot;
        GetObjectWorldPosition(spawn->exitPoint, &pos);
        GetObjectWorldRotation(spawn->exitPoint, &rot);
        PlaceObjectAtRest(rooster, &pos, &rot);
        if (released == 0) {
            firstSpawnPos = pos;
        }
        PlaySpawnAnimation(self, spawn);
        self->bombRoostersOut++;
        self->nextRoosterTime = g_gameClock.time + self->roosterDelay.Random();
        rooster->spawn = spawn;
        spawn->taken = 1;
        rooster->runSpeed = self->roosterClipSpeed;
    }
}

// Lets a chicken out of a random free spawn and schedules the next one; with the most out, none is
// scheduled until one is whacked.
void ReleaseChickenAtRandomSpawn(ChickenHuntManager* self)
{
    ChickenHuntSpawn* freeSpawns[CHICKEN_HUNT_SPAWN_CAPACITY];
    Vec4 position;
    Mat3 rotation;
    if (self->chickensOut >= self->maxChickens) {
        self->nextChickenTime = TIME_NEVER;
        return;
    }
    ChoosePoolObject(self->chickenPool);
    if (!self->chickenPool->chosenObject) {
        return;
    }
    s32 freeCount = 0;
    for (s32 i = 0; i < self->spawnCount; i++) {
        ChickenHuntSpawn* candidate = &self->spawns[i];
        if (!candidate->taken && !candidate->animationPlayer) {
            freeSpawns[freeCount++] = candidate;
        }
    }
    if (freeCount <= 0) {
        return;
    }
    ChickenHuntSpawn* spawn = freeSpawns[RandomIntInRange(0, freeCount - 1)];
    Chicken* chicken = (Chicken*)self->chickenPool->chosenObject;
    LaunchChosenPoolObject(self->chickenPool, 0);
    GetObjectWorldPosition(spawn->exitPoint, &position);
    GetObjectWorldRotation(spawn->exitPoint, &rotation);
    PlaceObjectAtRest(chicken, &position, &rotation);
    PlaySpawnAnimation(self, spawn);
    self->chickensOut++;
    self->nextChickenTime = g_gameClock.time + self->chickenDelay.Random();
    chicken->spawn = spawn;
    spawn->taken = 1;
}

// Counts out a bomb rooster that blew up. If the most were out, no other could come out, so the wait for the next
// release starts now.
void RemoveBombRooster(ChickenHuntManager* self, BombRooster* rooster)
{
    if (self->bombRoostersOut == self->maxBombRoosters) {
        self->nextRoosterTime = g_gameClock.time + self->roosterDelay.Random();
    }
    self->bombRoostersOut--;
}

// Counts a whacked chicken. At the goal the timer stops, and the hunt is won unless the time ran
// out first or Sly is going down; the bomb roosters still out then blow up.
void CountWhackedChicken(ChickenHuntManager* self, Chicken* chicken)
{
    self->chickensWhacked = ClampInt(self->chickensWhacked + chicken->countValue, 0, self->chickenGoal);
    if (self->chickensWhacked >= self->chickenGoal) {
        BombRooster* roosters[CHICKEN_HUNT_GATHER_MAX];
        s32 currentKey;
        s32 targetKey;
        GetStateWalkerCurrentKey(self->stageWalker, &currentKey);
        GetStateWalkerTargetKey(self->stageWalker, &targetKey);
        Controllable* player = GetActiveControllable();
        s32 hitPhase = player->descriptor()->getHitPhase(player);
        if (currentKey != CHICKEN_HUNT_STAGE_KEY_TIMED_OUT && targetKey != CHICKEN_HUNT_STAGE_KEY_TIMED_OUT
            && hitPhase != HIT_PHASE_DOWN) {
            SetStateWalkerTarget(self->stageWalker, CHICKEN_HUNT_STAGE_KEY_WON);
            s32 roosterCount = GatherObjectsOfClass(self->world, OBJECT_SEARCH_WORLD, CLASS_BOMB_ROOSTER_AGENT, NULL,
                                                    ARRAY_COUNT(roosters), roosters);
            for (s32 i = 0; i < roosterCount; i++) {
                ChangeAgentState(roosters[i], AGENT_STATE_DEFEATED, NULL);
            }
        }
        StopTimer(&g_timerElement);
    }
    ComputeChickenHuntRates(self);
    // If the most were out, no other could come out, so the wait for the next one starts now.
    if (self->chickensOut == self->maxChickens) {
        self->nextChickenTime = g_gameClock.time + self->chickenDelay.Random();
    }
    self->chickensOut--;
}

void HandleChickenHuntManagerNotification(ChickenHuntManager* self, s32 kind, void* arg)
{
    HandlePlacedObjectNotification(self, kind, arg);
    switch (kind) {
    case OBJECT_NOTIFY_ANIMATION_STOPPED: {
        s32 i;
        for (i = 0; i < self->spawnCount; i++) {
            if (self->spawns[i].animationPlayer == arg) {
                break;
            }
        }
        if (i < self->spawnCount) {
            self->spawns[i].animationPlayer = NULL;
        }
        break;
    }
    case OBJECT_NOTIFY_WALKER_EDGE_STARTED:
        if (arg == self->stageWalker) {
            s32 stage;
            GetStateWalkerCurrentKey(self->stageWalker, &stage);
            if (stage == CHICKEN_HUNT_STAGE_KEY_PLAYING) {
                g_minigameCountCaption.target = &self->chickensWhacked;
                g_minigameCountCaption.limit = &self->chickenGoal;
                SetWorldHudOwner(self->world, self);
                ShowTimer(&g_timerElement, self->timeLimit);
                SetTimerLimit(&g_timerElement, 0.0f, EndChickenHuntOnTimeout);
                StartTimerCounting(&g_timerElement);
            }
            if (self->lastStage == CHICKEN_HUNT_STAGE_KEY_PLAYING) {
                HideChickenHuntDisplays();
                SetWorldHudOwner(self->world, NULL);
            }
            self->lastStage = stage;
        }
        break;
    }
}
