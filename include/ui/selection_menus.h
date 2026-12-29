// SPDX-License-Identifier: CC0-1.0
// The functions and globals of selection_menus.cpp.
#ifndef SELECTION_MENUS_H
#define SELECTION_MENUS_H

#include "common.h"
#include "system/disc_file_key.h"
#include "ui/font_frame.h"
#include "world/game_progress.h"
#include "objects/object_link.h"
#include "math/ramp_profile.h"

struct Hideout;
struct HideoutCaption;
struct MovieSelector;
struct PadRecord;
struct SouvenirDisplay;

void StartSouvenirDisplay(SouvenirDisplay* self);
void SetupHideoutChoices(Hideout* self);
void StartHideout(Hideout* self);
void ShowHideoutCaptions(Hideout* self);
void MoveHideoutChoice(Hideout* self, PadRecord* pad);
void ConfirmHideoutChoice(Hideout* self);
void SetHideoutChoice(Hideout* self, s32 choice, s32 keyIndex);
void InitHideoutCaption(HideoutCaption* self);
void RestoreHideoutCamera(HideoutCaption* self);
void UpdateHideoutCaption(HideoutCaption* self);
void HandleHideoutCaptionInput(HideoutCaption* self, PadRecord* pad);
void SetHideoutCaptionOpen(HideoutCaption* self, s32 open);
void DrawHideoutCaption(HideoutCaption* self);
void InitMovieSelector(MovieSelector* self);
u32 IsMovieUnlocked(u32 movie);
void HandleMovieSelectorInput(MovieSelector* self, PadRecord* pad);
void SetMovieSelectorOpen(MovieSelector* self, s32 open);
void DrawMovieSelector(MovieSelector* self);

extern ObjectLink g_souvenirDisplayLinks[EPISODE_LEVEL_COUNT];
extern ObjectLink g_hideoutLinks[18];
#ifdef VERSION_EU
extern s32 g_hideoutEpisodeLines[];
#else
extern DiscFileKey g_hideoutEpisodeLines[];
#endif
extern DiscFileKey g_hideoutEnteredEpisodeLine;
extern f32 g_hideoutEpisodeLineGap;
extern f32 g_hideoutUnusedLockedScale;
extern RampProfile g_hideoutUnusedScaleRamp;
extern BuiltFrameStyle g_hideoutCaptionStyle;
extern f32 g_movieSelectorUnusedLockedScale;
extern BuiltFrameStyle g_movieSelectorStyle;

#endif
