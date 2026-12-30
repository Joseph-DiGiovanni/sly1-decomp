// SPDX-License-Identifier: CC0-1.0
// The pause menu's screen element (PauseMenu: pause_menu.cpp). Its pages are in pause_menu_page.h.
#ifndef PAUSE_MENU_H
#define PAUSE_MENU_H

#include "ui/pause_menu_page.h"
#include "ui/screen_element.h"
#include "system/disc_file_key.h"
#include "ui/font_frame.h"

struct GameProgress;
struct PadRecord;
struct StateWalker; // state_machine.h

// The pause menu (g_pauseMenuElement): a box of pages (PauseMenuPage, pause_menu_page.h). Three
// layers each ask for a page, and the highest one asking shows its page (SetPauseMenuLayerPage); the
// box grows from its center as it slides in and out.
struct PauseMenu : ScreenElement {
    s32 page;                   // the page on view (a PauseMenuPage)
    s32 cursor;                 // the highlighted item of that page
    s32 layerPages[PAUSE_MENU_LAYER_COUNT]; // the page each PauseMenuLayer asks for
    s32 queued;                 // 1 while a page waits for the slide out to finish
    s32 queuedPage;             // that page
    s32 savePage;               // the page whose choice started a save (CONFIRM_QUIT, which leaves the game
                                // once saved, or SAVE_GAME), PAUSE_MENU_PAGE_NONE for the autosave
    StateWalker* walker;        // the state walker a script passed with the page (ShowPauseMenuPageForWalker),
                                // which the race's "Try again?" sends to its answer's key
    f32 fade;                   // 0 to 1, the alpha of the menu and of the counter captions over it; on the
                                // main page it eases toward 1 - the right stick's push
    s32 voicePlaying;           // 1 while the page's voice line plays
};

#ifdef VERSION_EU
#include "system/memory_card.h"
#endif

#ifdef VERSION_EU
u16* GetMenuChoiceLabel(s32 page, s32 choice);
void FormatGameSummary(GameProgress* self, u16* dst);
#else
char* GetMenuChoiceLabel(s32 choice);
void FormatGameSummary(GameProgress* self, char* dst);
#endif
StateWalker* FindRaceStateWalker(void);
void BuildPauseMenuPage(PauseMenu* self);
void InitPauseMenu(PauseMenu* self);
void RunPauseMenuPageTransition(PauseMenu* self, s32 from, s32 to);
void SetPauseMenuOpen(PauseMenu* self, s32 open);
void ExitLevelFromPauseMenu(PauseMenu* self, s32 restart, s32 fadeStyle);
void QuitToTitleScreen(void);
void HandlePauseMenuInput(PauseMenu* self, PadRecord* input);
void SetPauseMenuLayerPage(PauseMenu* self, s32 layer, s32 page);
void SetPauseMenuMode(PauseMenu* self, s32 mode);
void ShowPauseMenu(PauseMenu* self);
void HidePauseMenu(PauseMenu* self);
void DrawPauseMenu(PauseMenu* self);
void SetPauseMenuPage(PauseMenu* self, s32 page);
void ActivatePauseMenuSelection(PauseMenu* self);
void CancelPauseMenuPage(PauseMenu* self);

extern s32 g_pausedPageChoices[];
extern s32 g_yesNoPageItems[];
extern s32 g_messagePageItems[];
extern s32 g_saveSlotPageItems[];
extern s32 g_optionsPageChoices[];
extern s32 g_controlsPageItems[];
extern char* g_menuChoiceLabels[];
extern char* g_newGameSlotText;
extern char* g_emptySlotText;
extern char* g_quitChoiceTexts[];
extern char* g_vibrationChoiceTexts[];
extern char* g_musicChoiceTexts[];
extern char* g_speakerChoiceTexts[];
extern char* g_lookControlChoiceTexts[];
extern char* g_turretControlChoiceTexts[];
extern char* g_jetPackControlChoiceTexts[];
extern DiscFileKey g_autosaveNoticeLine;
extern BuiltFrameStyle g_pauseMenuStyle;
extern f32 g_screenAdjustRateX;
extern f32 g_screenAdjustRateY;
extern s32 g_pausedPageItems[8];
extern s32 g_optionsPageItems[9];
extern char g_unusedMenuText[512];
extern char g_saveSlotLabel0[MENU_LABEL_CAPACITY];
extern char g_saveSlotLabel1[MENU_LABEL_CAPACITY];
extern char g_saveSlotLabel2[MENU_LABEL_CAPACITY];
extern char g_quitChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_vibrationChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_musicChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_speakerChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_lookControlChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_turretControlChoiceLabel[MENU_LABEL_CAPACITY];
extern char g_jetPackControlChoiceLabel[MENU_LABEL_CAPACITY];
extern f32 g_screenAdjustX;
extern f32 g_screenAdjustY;
extern f32 g_screenAdjustSavedX;
extern f32 g_screenAdjustSavedY;

#ifdef VERSION_EU
extern s32 g_languagePageItems[8];
extern u16 g_wideSaveSlotLabels[MEMORY_CARD_SLOT_COUNT][256];
#endif

#endif
