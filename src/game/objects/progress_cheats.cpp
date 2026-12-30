// SPDX-License-Identifier: CC0-1.0
// Three of the button codes (pad_input.cpp): collect the level's clue bottles, give every vault reward, unlock
// every level. Also whether the last vault must stay shut.
#include "common.h"
#include "objects/class_id.h"
#include "objects/progress_cheats.h"
#include "objects/collectible.h"
#include "objects/base_object.h"
#include "world/world.h"
#include "ui/screen_element.h"
#include "ui/element_stack.h"
#include "objects/object_finder.h"
#include "world/game_progress.h"
#include "world/world_load_request.h"
#include "world/world_load.h"
#include "objects/object_class.h"

// The most clue bottles the button code finds at once.
#define CLUE_BOTTLE_GATHER_CAPACITY 256

// The button code "Collect All Clue Bottles in Current Level": finds every bottle and removes
// the breakables that hold them.
void CollectAllClueBottles(s32 arg)
{
    ClueBottle* bottles[CLUE_BOTTLE_GATHER_CAPACITY];
    s32 count = GatherObjectsOfClass(g_currentWorld, OBJECT_SEARCH_UNATTACHED | OBJECT_SEARCH_WORLD,
                                     CLASS_CLUE_BOTTLE, NULL, ARRAY_COUNT(bottles), bottles);
    for (s32 i = count - 1; i >= 0; i--) {
        MarkClueBottleFound(bottles[i]);
        if (bottles[i]->parent && IsObjectOfKind(bottles[i]->parent, CLASS_BREAKABLE)) {
            BaseObject* holder = bottles[i]->parent;
            holder->desc->removeFromParent(holder);
        }
    }
    g_clueBottleCaption.vt->show(&g_clueBottleCaption);
}

// The button code "Unlock All Thievius Raccoonus Pages" (value VAULT_REWARD_ALL).
void SetVaultRewards(s32 value)
{
    g_saveData->vaultRewards = value;
}

// Whether a vault with this reward must stay shut: the last of the game's vaults opens only once the
// story is finished.
s32 IsLastVaultLocked(s32 reward)
{
    if ((g_saveData->vaultRewards & VAULT_REWARD_ALL) == VAULT_REWARD_ALL) {
        return 0;
    }
    if (ComputeCompletedGoals() & LEVEL_FLAG_KEY) {
        return 0;
    }
    if (((g_saveData->vaultRewards | reward) & VAULT_REWARD_ALL) != VAULT_REWARD_ALL) {
        return 0;
    }
    return 1;
}

// Opens an episode (EPISODE_NONE: the one being played): all its levels count as visited and its key locks as
// opened.
void UnlockEpisode(s32 index)
{
    if (index == EPISODE_NONE) {
        index = g_saveData->episodeIndex;
    }
    EpisodeProgress* episode = &g_saveData->episodes[index];
    for (s32 i = 0; i < EPISODE_LEVEL_COUNT; i++) {
        episode->levels[i].flags |= LEVEL_FLAG_VISITED;
    }
    episode->flags |= EPISODE_FLAG_VISITED | EPISODE_FLAG_KEY_LOCKS;
}

// The button code "Unlock All Levels". In the hideout it reloads the level, so that the episode
// choice shows them.
void UnlockAllLevels(s32 arg)
{
    for (s32 i = 0; i < EPISODE_COUNT; i++) {
        UnlockEpisode(i);
    }
    if (g_elementStack.resumeState == ELEMENT_STACK_HIDEOUT) {
        ReloadLevel(RELOAD_LEVEL_KEEP_LIVES);
    }
}
