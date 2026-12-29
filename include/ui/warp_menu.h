// SPDX-License-Identifier: CC0-1.0
// The functions and globals of warp_menu.cpp.
#ifndef WARP_MENU_H
#define WARP_MENU_H

#include "common.h"
#include "ui/font_frame.h"
#include "world/game_progress.h"
#include "objects/object_link.h"
#include "math/ramp_profile.h"
#include "ui/warp_page.h"

struct Camera;
struct FadedTransform;
struct GsColor;
struct PadRecord;
struct Vec4;
struct WarpMenu;
struct WarpPage;

s32 GetCurrentWarpEntry(void);
s32 IsWarpEntryAvailable(WarpPage* self, s32 entry, s32* outEpisode, s32* outLevel);
s32 IsWarpEntryReachable(WarpPage* page, s32 entry);
void StartWarpPage(WarpPage* self);
void PostLoadWarpPage(WarpPage* self);
void SelectWarpPageEntry(WarpPage* self, s32 entry);
void SetPendingWarpEntry(WarpPage* self, s32 entry, s32 reversed);
void AnnouncePendingWarpEntry(WarpPage* self);
void UpdateWarpPage(WarpPage* self, f32 dt);
void DrawWarpPageTree(WarpPage* self, Camera* view, FadedTransform* parent);
void HandleWarpPageNotification(WarpPage* self, s32 kind, void* arg);
void SetWarpPageMode(WarpPage* self, s32 next);
void SetWarpCursor(WarpPage* self, s32 cursor, s32 openKind);
void BeginWarpPageClose(WarpPage* self);
void MoveWarpCursor(WarpPage* self, s32 direction);
void ProjectWarpEntryToScreen(WarpPage* self, s32 entry, s32 useSideAnchor, Vec4* out);
void MoveWarpMarkerToEntry(WarpPage* self, s32 entry);
void InitWarpMenu(WarpMenu* self);
void HandleWarpMenuInput(WarpMenu* self, PadRecord* pad);
void SetWarpMenuOpen(WarpMenu* self, s32 open);
void DrawColoredCircle(f32 centerX, f32 centerY, f32 radius, f32 angle, s32 segments, GsColor centerColor,
                       GsColor rimColor, s32 flags);
void DrawWarpMenu(WarpMenu* self);

extern f32 g_warpMenuUnavailableScale;
extern s32 g_warpHubGateFlags[];
extern ObjectLink g_warpPageLinks[];
extern s32 g_pendingWarpEntry;
extern RampProfile g_warpMarkerRamp;
extern RampProfile g_warpRingScaleRamp;
extern RampProfile g_warpPictureRampFromMenu;
extern RampProfile g_warpPictureRampFromFade;
extern WarpCursorMoves g_tideOfTerrorWarpCursors[];
extern WarpCursorMoves g_sunsetSnakeEyesWarpCursors[];
extern WarpCursorMoves g_viciousVoodooWarpCursors[];
extern WarpCursorMoves g_fireInTheSkyWarpCursors[];
extern WarpCursorMoves g_coldHeartOfHateWarpCursors[];
extern WarpCursorMoves* g_warpCursorTables[EPISODE_COUNT];
extern BuiltFrameStyle g_warpMenuStyle;
extern f32 g_warpKeyIconScale;
extern f32 g_warpUnusedScale0;
extern f32 g_warpUnusedScale1;
extern f32 g_warpRingRadius;
extern f32 g_warpInnerRingRadius;
extern s32 g_pendingWarpEntryReversed;
extern char g_unusedJojoText[];
extern char g_buildDateText[16];
extern char g_buildStampText[12];

#endif
