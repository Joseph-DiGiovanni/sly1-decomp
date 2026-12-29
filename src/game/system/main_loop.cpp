// SPDX-License-Identifier: CC0-1.0
// The main loop with the game's startup: the initializers run in order, the IOP's modules and the
// microprograms of the vector units.
#include "common.h"
#include "render/gs_color.h"
#include "world/world_load_request.h"
#include "system/disc_sync.h"
#include "sdk/dma_channel.h"
#include "camera/camera.h"
#include "player/aim_spot.h"
#include "system/disc_access.h"
#include "render/display.h"
#include "ui/font.h"
#include "system/game_clock.h"
#include "world/game_progress.h"
#include "sdk/global_constructors.h"
#include "render/draw_requests.h"
#include "system/heap.h"
#include "sdk/iop_file_client.h"
#include "sdk/iop_module_loader.h"
#include "sdk/iop_reset.h"
#include "system/memory_card.h"
#include "ui/movie_player.h"
#include "ui/screen_element_set.h"
#include "world/world_load.h"
#include "system/pad_input.h"
#include "animation/animation.h"
#include "player/leap_target_point.h"
#include "ui/screen_owner.h"
#include "player/climbable.h"
#include "render/packet_writer.h"
#include "script/object_loading.h"
#include "sdk/remote_call.h"
#include "render/render_frame.h"
#include "audio/sound_system.h"
#include "player/sneak_targets.h"
#include "system/threads.h"
#include "effects/particle_system.h"
#include "world/world.h"
#include "ui/screen_fade.h"
#include "ui/element_stack.h"
#include "ee_registers.h"
#include "ui/load_progress.h"
#include "sdk/cdvd.h"
#include "sdk/dma.h"
#include "system/main_loop.h"
#include "kernel_calls.h"
#include "render/vu_programs.h"

#define STARTUP_UNSHOWN_COUNT 3     // the first initializers, before a loading bar could be drawn

typedef void (*StartupFn)(void);

const char* g_iopModuleNames[] = {
    "sio2man.irx", "padman.irx", "mcman.irx",
    "mcserv.irx", "libsd.irx", "989snd.irx",
};

// What startup runs, in order. The last but one opens the title screen.
StartupFn g_startupInitializers[] = {
    InitAnimationModule, InitHeap, InitDmaChannels, CreateRenderThread, InitDisplay, LoadIopModules,
    InitDiscAccessModule, ResetDiscSectorCheck, InitPadSystem, RegisterButtonCodes, InitRenderFrames,
    ClearDefaultFont, InitObjectProperties, InitCameraModule, InitSoundSystem, InstallScreenElements,
    InitGlobalElementStack, InitAimSpotList, InitLeapTargetPointList, InitClimbableList,
    InitSneakTargetLists, LoadVu0Microprograms, LoadVu1Microprograms, InitParticleStatePackets,
    InitDrawGroupMarkers, ResetGameClockTick, InitMemoryCardSystem, InitGameSession, CreateMovieDisplayThread,
};

// The program's arguments, which the game ignores.
s32 g_mainArgumentCount;
char** g_mainArguments;

// Plays the queued movies, but not while the screen fades out: they wait for its end.
static inline void PlayMoviesUnlessFadingOut()
{
    if (g_moviePlayer.queued && g_screenFade.mode != SCREEN_FADE_MODE_FADING_OUT) {
        DrainRenderFrames(1);
        PlayQueuedMovies(&g_moviePlayer);
    }
}

// The program: startup, then one pass a frame, forever. The frame's world update and drawing are
// skipped while no world is loaded; BeginRenderFrame waits for a free render frame and so keeps the
// loop to the display's rate.
extern "C" void RunMainLoop(s32 argumentCount, char** arguments)
{
    RunConstructorsOnce();
    g_mainArgumentCount = argumentCount;
    g_mainArguments = arguments;
    RunStartupInitializers();
    while (1) {
        // A queued movie plays before the next world loads, or after it.
        PlayMoviesUnlessFadingOut();
        if (g_worldLoadRequest.queued) {
            DrainRenderFrames(1);
            RunPendingWorldLoad(&g_worldLoadRequest);
        }
        PlayMoviesUnlessFadingOut();

        UpdatePadConnection(&g_padRecord);
        RunCompletedButtonCode();
        UpdateMemoryCard(&g_memoryCard);
        UpdateElementStack(&g_elementStack);
        AddElapsedTime(g_gameClock.dt);

        if (g_currentWorld) {
            UpdateCameraLocation(g_camera);
            BeginRenderFrame();
            AdvanceGameClock(&g_gameClock);
            if (g_currentWorld->desc->update) {
                g_currentWorld->desc->update(g_currentWorld, g_gameClock.dt);
            }
            QueueWorldDraws(g_currentWorld, g_camera);
            QueueScreenElementDraws(&g_elementStack);
            SubmitDeferredRequests(g_currentWorld, g_camera);
            DrawAllScreenElements(&g_elementStack);
            SubmitRenderFrame();
        }
        g_frameCount++;
    }
}

// Sets up the disc library and has the drive read DVDs. Hangs if the disc in the drive is not a PS2 DVD.
static inline void OpenGameDisc()
{
    InitDiscLibrary(DISC_INIT_MODE_INIT);
    if (!RefreshDiscType()) {
        for (;;) {
        }
    }
    SetMediaModeForGameDisc();
    ForgetFileClient();
}

// Restarts the IOP with the disc's own image and loads the game's modules there. The remote calls and
// the disc have to be set up both before the reset, to read the image, and after it. Hangs if the disc in
// the drive is not a PS2 DVD.
void LoadIopModules()
{
    char path[256];
    FormatDiscPath(path, "ioprp243.img", 1);
    InitRemoteCalls(0);
    OpenGameDisc();
    while (!ResetIop(path)) {
    }
    while (!IsIopResetDone()) {
    }
    InitRemoteCalls(0);
    ForgetModuleLoader();
    OpenGameDisc();
    WaitDiscReady(0);
    TestDiscReadDone(1);
    for (s32 i = 0; i < ARRAY_COUNT(g_iopModuleNames); i++) {
        FormatDiscPath(path, g_iopModuleNames[i], 1);
        while (LoadIopModuleFile(path, 0, NULL) < 0) {
        }
    }
}

// Loads VU0's microprograms: the codes that load them travel in the chain's DMA tags.
void LoadVu0Microprograms(void)
{
    g_vif0Channel->chcr.control.transferTags = 1;
    SyncCache(CACHE_WRITE_BACK_DATA);
    StartDmaChain(g_vif0Channel, g_vu0ProgramChain);
    WaitDmaChannel(g_vif0Channel, DMA_WAIT_BLOCK, 0);
    g_vif0Channel->chcr.control.transferTags = 0;
}

// Loads VU1's microprograms.
void LoadVu1Microprograms()
{
    g_vif1Channel->chcr.control.transferTags = 1;
    SyncCache(CACHE_WRITE_BACK_DATA);
    StartDmaChain(g_vif1Channel, g_vu1ProgramChain);
    WaitDmaChannel(g_vif1Channel, DMA_WAIT_BLOCK, 0);
    g_vif1Channel->chcr.control.transferTags = 0;
}

// Runs the startup initializers. It reports the steps left to a loading bar, which is never shown
// (load_progress.h), once the DMA channels it would be drawn through are set up.
// Bug: US starts the count without the steps before that, yet counts them down as well, so it goes below 0.
void RunStartupInitializers(void)
{
    LoadProgress progress;

    // The bar would be blue; the rest gray, then yellow and then red while the count stalls.
    InitLoadProgress(&progress, GsColor(0x7F0000), GsColor(0x3F3F3F), GsColor(0x003F3F), GsColor(0x00003F));
#ifdef VERSION_EU
    s32 stepsLeft = ARRAY_COUNT(g_startupInitializers);
#else
    s32 stepsLeft = ARRAY_COUNT(g_startupInitializers) - STARTUP_UNSHOWN_COUNT;
#endif
    SetScreenOwner(SCREEN_OWNER_STARTUP);
    BeginLoadProgress(&progress);
    for (s32 i = 0; i < ARRAY_COUNT(g_startupInitializers); i++, stepsLeft--) {
#ifdef VERSION_EU
        if (g_gifChannel) {
            UpdateLoadProgress(&progress, stepsLeft);
        }
#else
        if (i >= STARTUP_UNSHOWN_COUNT) {
            UpdateLoadProgress(&progress, stepsLeft);
        }
#endif
        g_startupInitializers[i]();
    }
    UpdateLoadProgress(&progress, 0);
    EndLoadProgress(&progress);
    ClearScreenOwner(SCREEN_OWNER_STARTUP);
}
