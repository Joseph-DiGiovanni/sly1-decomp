// SPDX-License-Identifier: CC0-1.0
// The Binocucom's screen element (BinocucomScreen: binocucom.cpp). The conversations held without the Binocucom use its
// text box, and the turret's sight its reticle.
#ifndef BINOCUCOM_H
#define BINOCUCOM_H

#include "render/gs_color.h"
#include "ui/screen_element.h"
#include "ui/game_char.h"
#include "ui/font_frame.h"
#include "objects/placed_object.h"
#include "math/quadratic_curve.h"
#include "math/ramp_profile.h"

struct GifWriter;
struct MarkerCandidate;
struct NotchedEdge;
struct PadRecord;
struct PaddedQuadratic;
struct Vec4;
struct Collider;     // collider.h
struct Effect;       // effect.h
struct PlacedObject; // placed_object.h
struct StepSequence; // step_sequence.h

// A marker the Binocucom keeps on an object in view (UpdateBinocucomMarkersOfKind).
struct BinocucomMarker {
    Collider* target;           // the clue bottle or breakable the marker shows
    Effect* effect;             // the marker's effect on it
};

// What the Binocucom screen shows (BinocucomScreen::state). LOOK and CONVERSATION draw the
// Binocucom's view itself; the captions use only its text box, for conversations held without it,
// and the turret sight only its reticle.
enum BinocucomState {
    BINOCUCOM_STATE_NONE = -1,              // before SetupBinocucomScreen
    BINOCUCOM_STATE_OFF = 0,                // not shown
    BINOCUCOM_STATE_LOOK = 1,               // Sly looks through the Binocucom: the whole view, the stick
                                            // hints, the vault rewards' markers and labels; the aim follows
                                            // the sticks
    BINOCUCOM_STATE_CONVERSATION = 2,       // a conversation held through the Binocucom
                                            // (SEQUENCE_MODE_CONVERSATION) over the whole view; the heads in the
                                            // portrait windows turn with the sticks (QueuePortraitDraw)
    BINOCUCOM_STATE_FRAMED_CAPTION = 3,     // a conversation shown at once (SEQUENCE_MODE_FRAMED_CAPTION): no
                                            // view, the text box in its frame, the portraits beside it
    BINOCUCOM_STATE_CUTSCENE_CAPTION = 4,   // a cutscene's captions (SEQUENCE_MODE_CUTSCENE): no view, two
                                            // wider and smaller lines lower down, the portraits at their
                                            // speakers' points in the world
    BINOCUCOM_STATE_TURRET_SIGHT = 5,       // the sight of the turret in use (HandleTurretActivation): the
                                            // reticle alone, held below its resting place, its colors by what
                                            // it aims at
};

// The sides of the view an arrow points off screen toward (BinocucomScreen::arrowWanted).
enum BinocucomArrow {
    BINOCUCOM_ARROW_LEFT = 0,
    BINOCUCOM_ARROW_RIGHT = 1,
    BINOCUCOM_ARROW_UP = 2,
    BINOCUCOM_ARROW_DOWN = 3,
    BINOCUCOM_ARROW_COUNT
};

// BinocucomScreen::reticlePalette: the reticle's colors by what the turret's sight aims at
// (AimTurret); DrawBinocucomReticle picks the color pair, and the target camera does not zoom out
// on yellow (UpdateTargetCameraController).
enum ReticlePalette {
    RETICLE_PALETTE_BLUE = 0,       // nothing of note (gray and white on the turret sight)
    RETICLE_PALETTE_YELLOW = 1,     // a guard or one of the objects the turret highlights
    RETICLE_PALETTE_RED = 2,        // the player or Murray
};

// The line breaks the Binocucom's text keeps (US, BinocucomScreen::lineBreaks), and the markers it
// holds (BinocucomScreen::markers).
#define BINOCUCOM_LINE_BREAK_CAPACITY 16
#define BINOCUCOM_MARKER_CAPACITY 31

// The Binocucom's screen element (g_binocucomScreen), pushed on g_elementStack when Sly raises the
// Binocucom, when he mans a turret and when a step sequence shows its text (ShowStepSequenceText). Its view: the screen
// darkened above and below the two fused eyepieces, their colored rim, the reticle, the compass,
// the zoom gauge and, while Sly looks, the stick hints, the arrows toward off-screen clue bottles
// and breakables and the Binocucom labels (the episode's blueprints and the Computer Hacking
// reward). In a conversation it types the sequence's message out in the text box at the bottom;
// g_leftPortrait and g_rightPortrait are the speakers' portrait windows beside it.
struct BinocucomScreen : ScreenElement {
    s32 state;                  // a BinocucomState (SetBinocucomState)
    f32 stateSince;             // when the state was entered; unused
    f32 textSince;              // when the text was set: its typing starts here
#ifndef VERSION_EU
    // PAL keeps the line breaks in the base's `lines`
    s32 lineCount;              // line breaks found in the text
    s32 lineBreaks[BINOCUCOM_LINE_BREAK_CAPACITY]; // the character index of each
    u8 reserved[64];
#endif
    f32 charsPerSecond;         // the typing speed: a line with a set length (its animation's or its own duration) is
                                // typed a little before it ends (StartSequenceStep)
    Rgba textColor;             // the speaker's color
#ifdef VERSION_EU
    u8 buttonGlyph;             // the glyph of the button a step waits for, drawn pulsing beside the text (0 none)
#else
    char buttonGlyph;           // the glyph of the button a step waits for, drawn pulsing beside the text (0 none)
#endif
    PlacedObject* subject;      // the object a line is about, which the target camera looks at
                                // (UpdateTargetCameraController)
    f32 targetZoom;             // 0 to 1, the zoom a step waits for the camera to reach
    f32 aimX;                   // the reticle's offset from its resting place, eased toward the sticks
                                // (HandleBinocucomInput)
    f32 aimY;
    f32 colorPhase;             // the angle the rim's and reticle's color wave has turned, faster with the
                                // right stick
    Font* compassFont;          // a smaller copy of the font, for the compass
    f32 compassScroll;          // 0 to 1, how far the compass's ticks have scrolled while a stick is pushed sideways
    s32 lensMaskQwc;            // the length of lensMaskPacket in quadwords
    u8* lensMaskPacket;         // the GS packet of the darkened bands around the eyepieces, built once
                                // (SetupBinocucomScreen) and sent each frame the view shows (DrawBinocucomScreen)
    s32 reticlePalette;         // a ReticlePalette (AimTurret)
    StepSequence* sequence;     // the sequence whose text it shows, null while Sly only looks
    s32 markersOn;              // 1 while the blueprints' markers are kept (UpdateBinocucomMarkers)
    s32 savedMarkersOn;         // markersOn when the screen was last closed (SetBinocucomScreenOpen)
    s32 arrowWanted[BINOCUCOM_ARROW_COUNT]; // 1 for each side a wanted object lies off screen
                                            // (UpdateBinocucomMarkersOfKind)
    f32 arrowGlow[BINOCUCOM_ARROW_COUNT]; // each side's arrow brightness, ramped toward arrowWanted
    f32 lastMarkerTime;         // when the last marker started; 0 for none since the markers were turned on or off
    s32 markerCount;            // the markers below
    BinocucomMarker markers[BINOCUCOM_MARKER_CAPACITY];
#ifdef VERSION_EU
    u8 unused[12];
#else
    u8 unused[8];
#endif
};

#ifdef VERSION_EU
typedef char check_BinocucomScreen[sizeof(BinocucomScreen) == 0x6E8 ? 1 : -1];
#else
typedef char check_BinocucomScreen[sizeof(BinocucomScreen) == 0x458 ? 1 : -1];
#endif

// The two blues of the Binocucom, which the portrait windows use too.
extern GsColor g_binocucomBlueColor;
extern GsColor g_binocucomDarkBlueColor;

void InitNotchedEdge(NotchedEdge* edge, const PaddedQuadratic* parabola, f32 notchWidth, f32 notchDepth, s32 steps);
f32 EvaluateNotchedEdge(const NotchedEdge* edge, s32 step);
void InitBinocucomScreen(BinocucomScreen* self, s32 index);
void ClearBinocucomScreen(BinocucomScreen* self);
void SetupBinocucomScreen(BinocucomScreen* self);
void DrawBinocucomCompass(BinocucomScreen* self, GifWriter* gs);
void DrawBinocucomZoomGaugeAndStickHints(BinocucomScreen* self, GifWriter* gs);
void DrawBinocucomReticle(BinocucomScreen* self, GifWriter* gs);
void DrawBinocucomRim(BinocucomScreen* self, GifWriter* gs);
s32 CompareObjectsFarthestFirst(const void* first, const void* second);
void DrawBinocucomLabels(BinocucomScreen* self, GifWriter* gs);
void DrawBinocucomRewardOverlays(BinocucomScreen* self, GifWriter* gs);
void SetBinocucomScreenMode(BinocucomScreen* self, s32 mode);
void SetBinocucomState(BinocucomScreen* self, s32 state);
s32 CompareMarkerCandidates(MarkerCandidate* a, MarkerCandidate* b);
s32 CompareClueBottleCandidates(MarkerCandidate* a, MarkerCandidate* b);
void GetMarkerTargetPosition(PlacedObject* target, Vec4* position, f32* radius);
s32 GetMarkerEffectPoints(void* source, s32 maxPoints, void* points);
void SetBinocucomMarkersOn(BinocucomScreen* self, s32 markersOn, s32 removeNow);
void UpdateBinocucomMarkers(BinocucomScreen* self, PadRecord* pad);
void HandleBinocucomInput(BinocucomScreen* self, PadRecord* pad);
void SetBinocucomScreenOpen(BinocucomScreen* self, s32 open);
void ResetBinocucomScreen(BinocucomScreen* self);
void SetBinocucomText(BinocucomScreen* self, const GameChar* text);
s32 IsBinocucomTextTyped(BinocucomScreen* self);
void SetBinocucomSubject(BinocucomScreen* self, PlacedObject* subject);
void SetBinocucomTargetZoomPercent(BinocucomScreen* self, f32 percent);
f32 GetBinocucomSlideInTime(BinocucomScreen* self);
f32 GetBinocucomSlideOutTime(BinocucomScreen* self);
void DrawBinocucomScreen(BinocucomScreen* self);
void GetBinocucomReticleCenter(BinocucomScreen* self, f32* x, f32* y);
void StartBinocucomScreen(BinocucomScreen* self);
void EndBinocucomScreen(BinocucomScreen* self);

extern s32 g_binocucomStickHintOffset;
extern PaddedQuadratic g_binocucomTopEdgeParabola;
extern PaddedQuadratic g_binocucomBottomEdgeParabola;
extern PaddedQuadratic g_binocucomReticleParabola;
extern GsColor g_binocucomMaskColor;
extern GsColor g_binocucomReticleOrange;
extern GsColor g_binocucomReticleDarkRed;
extern GsColor g_binocucomReticleYellow;
extern GsColor g_binocucomReticleDarkYellow;
extern GsColor g_binocucomReticleWhite;
extern GsColor g_binocucomReticleLightGray;
extern GsColor g_binocucomGreen;
extern s32 g_binocucomMarkerRewardMasks[];
#ifdef VERSION_EU
extern s32 g_binocucomCompassPoints[];
#else
extern const char* g_binocucomCompassPoints[];
#endif
extern BuiltFrameStyle g_binocucomTextBoxStyle;
extern BuiltFrameStyle g_binocucomLabelStyle;
extern f32 g_binocucomLabelFocusedScale;
extern f32 g_binocucomLabelUnfocusedScale;
extern Vec4 g_binocucomLabelFocusPoint;
extern PaddedQuadratic g_binocucomLabelAlphaCurve;
extern RampProfileHead g_binocucomLabelAlphaRamp;
extern f32 g_binocucomLabelUnfocusedAlpha;
extern RampProfileHead g_binocucomLabelScaleRamp;
extern f32 g_binocucomLabelWidth;
extern f32 g_binocucomLabelOffsetX;
extern f32 g_binocucomLabelOffsetY;
extern f32 g_binocucomLabelLeaderOffsetX;
extern f32 g_binocucomLabelLeaderOffsetY;
extern f32 g_binocucomArrowCornersX[BINOCUCOM_ARROW_COUNT][4];
extern f32 g_binocucomArrowCornersY[BINOCUCOM_ARROW_COUNT][4];
extern f32 g_binocucomArrowPulseRate;
extern RampProfileHead g_binocucomArrowGlowRamp;
extern f32 g_binocucomMarkerInterval;

#endif
