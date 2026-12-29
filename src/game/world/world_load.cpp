// SPDX-License-Identifier: CC0-1.0
// The world load (world_load_request.h): asking for another level, replacing the world with it between two
// frames, and starting the current level again.
#include "common.h"
#include "render/gs_color.h"
#include "audio/sound_volume_channel.h"
#include "objects/class_id.h"
#include "ui/screen_fade.h"
#include "ui/screen_owner.h"
#include "world/world.h"
#include "system/buffered_stream.h"
#include "system/disc_file_range.h"
#include "ui/load_progress.h"
#include "world/game_progress.h"
#include "system/memory_card.h"
#include "system/pad_record.h"
#include "world/level_data_ids.h"
#include "camera/camera.h"
#include "objects/signal_repeater.h"
#include "system/game_clock.h"
#include "world/world_load.h"
#include "world/arrival_point.h"
#include "system/pad_input.h"
#include "world/assist_controller.h"
#include "script/object_loading.h"
#include "ui/selection_menus.h"
#include "audio/sound_system.h"
#include "physics/world_contacts.h"
#include "world/world_load_request.h"
#include "render/draw_requests.h"
#include "sdk/memory_set.h"
#include "ui/screen_element.h"
#include "objects/object_finder.h"

// Starts with no world wanted and none loaded.
WorldLoadRequest::WorldLoadRequest()
{
    key = NULL;
    flags = 0;
    arrivalScopeId = arrivalPointId = OBJECT_ID_NONE;
    FillMemory(&current, 0, sizeof(current));
}

WorldLoadRequest g_worldLoadRequest;

// Asks for a world to be loaded before the next frame, unless a load is already waiting.
void QueueWorldLoad(WorldLoadRequest* self, const DiscFileKey* key, s32 arrivalPointId, s32 arrivalScopeId, s32 flags)
{
    if (!self->queued) {
        self->queued = 1;
        self->key = key;
        self->arrivalPointId = arrivalPointId;
        self->arrivalScopeId = arrivalScopeId;
        self->flags = flags;
    }
}

// Saves the game after a change of level, once the player has been told of autosaving.
static inline void AutosaveLevelChange(void)
{
    if (g_saveData->flags & GAME_FLAG_AUTOSAVE_NOTICE_SEEN) {
        CardSlot* saved = g_memoryCard.saveSlot;
        if (saved && (saved->data.episodeIndex != g_saveData->episodeIndex
                      || saved->data.levelIndex != g_saveData->levelIndex)) {
            StartMemoryCardSave(&g_memoryCard);
        }
    }
}

// Carries out the queued load: replaces the world, if another is wanted, and saves the game when autosave is
// on, then puts Sly at the arrival point. A world that is not on the disc leaves the old one running. The
// load reports to a loading bar, which is never shown (load_progress.h).
void RunPendingWorldLoad(WorldLoadRequest* self)
{
    SetScreenOwner(SCREEN_OWNER_WORLD_LOAD);
    if (self->key) {
        DiscFileRange file;
        DiscFileKey requested = *self->key;
        LoadProgress progress;
        self->key = NULL;
        if (!LocateDiscFile(&file, &requested)) {
            goto end;
        }
        s32 isNewLevel = !IsSameDiscFile(&requested, &self->current);
        // The bar would be green on gray, the gray turning yellow and then red while the count stalls.
        InitLoadProgress(&progress, GsColor(0x3F00), GsColor(0x3F3F3F), GsColor(0x3F3F), GsColor(0x3F));
        BufferedStream stream(sizeof(g_sharedBuffers.levelStream), g_sharedBuffers.levelStream,
                              BUFFERED_STREAM_FLAG_LOW_LEVEL_DISC | BUFFERED_STREAM_FLAG_PACKED);
        stream.SetProgress(&progress);
        stream.BeginProgress();
        if (!OpenBufferedDiscFileStream(&stream, &file)) {
            goto end;
        }
        ResetWorldSubsystems(g_currentWorld);
        g_currentWorld = NULL;
        ReadLevelFileHeader(isNewLevel, &stream);
        SetGameClockTime(&g_gameClock, 0.0f);
        SetPadSelectFlags(PAD_SELECT_LEVEL_LOAD);
        self->current = requested;
        EnterLevel(&self->current, self->flags);
        g_currentWorld = (World*)CreateObject(CLASS_WORLD, NULL, NULL, CREATED_WORLD_ID, SCRIPT_ENTRY_NONE);
        SetVolumeChannelFactor(VOLUME_ROW_WORLD_LOAD, VOLUME_CHANNEL_EFFECTS, 0.0f);
        g_currentWorld->desc->load(g_currentWorld, &stream);
        CloseBufferedStream(&stream);
        stream.EndProgress();
        AutosaveLevelChange();
    }
    ResetCamera(g_camera, 1);
    UpdateSoundSystem();
    SetVolumeChannelFactor(VOLUME_ROW_WORLD_LOAD, VOLUME_CHANNEL_EFFECTS, 1.0f);
    PlacePlayerAtArrivalId(g_currentWorld, self->arrivalPointId, self->arrivalScopeId);
    NotifyAssistControllerLoaded(&g_assistController);
    ResetCounter(&g_sprintSpeedUpCounter);
    RestoreHideoutCamera(&g_hideoutCaptionText);
    UpdateWorldContacts(g_currentWorld, 0);
    UpdateCamera(g_camera, 0, g_gameClock.step);
    if (self->flags & WORLD_LOAD_FLAG_SHOW_LIVES) {
        g_livesCaption.vt->show(&g_livesCaption);
    }
    SetGameClockScale(1.0f);
end:
    ResetVolumeChannelFactors();
    // Bug: g_currentWorld is null here when the first load of all fails.
    SetVolumeChannelFactor(VOLUME_ROW_LEVEL_MUSIC, VOLUME_CHANNEL_MUSIC, g_currentWorld->musicVolume);
    ClearScreenOwner(SCREEN_OWNER_WORLD_LOAD);
    self->queued = 0;
}

// Starts the current level again, from its beginning or from the last checkpoint; mode is a ReloadLevelMode.
void ReloadLevel(s32 mode)
{
    s32 loadFlags;
    SetMasterVolume(0.0f);
    switch (mode) {
    case RELOAD_LEVEL_KEEP_LIVES:
        loadFlags = 0;
        break;
    case RELOAD_LEVEL_FROM_CHECKPOINT:
        ReloadLevelFromCheckpoint(&g_flagTable);
        return;
    case RELOAD_LEVEL_RESET_LIVES:
        loadFlags = WORLD_LOAD_FLAG_RESET_LIVES;
        break;
    case RELOAD_LEVEL_NEW_SESSION:
        loadFlags = WORLD_LOAD_FLAG_NEW_SESSION;
        break;
    }
    QueueWorldLoad(&g_worldLoadRequest, &g_worldLoadRequest.current, OBJECT_ID_NONE, OBJECT_ID_NONE, loadFlags);
}
