// SPDX-License-Identifier: CC0-1.0
// The text reader (font.cpp): reads a text character by character and acts on the codes in it.
//
//   ~RRGGBB   draw in this color; "~." goes back to the default color
//   &k        change to the font with key k (g_fontEscapeKeys); "&." goes back to the default font
//   ^dd       scale by d.d; "^." takes the scale back
//
// A code's character twice stands for itself.
#ifndef TEXT_READER_H
#define TEXT_READER_H

#include "common.h"
#include "math/shapes.h"
#include "ui/font.h"

// A text's color with no tint: red, green and blue at the GS's 1.0, and opaque, which is 0xFF for a text.
#define TEXT_COLOR_NO_TINT 0xFF808080
// The same, slightly translucent.
#define TEXT_COLOR_TRANSLUCENT 0xDF7F7F7F
// The code that makes the text after it gold.
#define TEXT_GOLD "~b2a83d"

struct TextReader {
    TextReader(char* string, Font* font);

    char* text;             // the text
    char* cur;              // the next character
    Font* font;             // the font the characters are drawn in: defaultFont or inlineFont
    Font* defaultFont;
    Font inlineFont;        // the font a code changed to, at the default font's line height
    s32 fontChanged;        // a code has changed the font since the last character drawn
    Rgba color;             // the color the characters are drawn in
    Rgba baseColor;         // the color outside inlineFont: the default one or a code's
    Rgba defaultColor;
    Rgba inlineFontColor;   // the color of inlineFont's characters
};

// The reader of the version's texts.
#ifdef VERSION_EU
struct PalTextReader;
typedef PalTextReader GameTextReader;
#else
typedef TextReader GameTextReader;
#endif

void RewindTextReader(GameTextReader* self);
void SetTextDefaultColor(GameTextReader* self, GsColor color);
s32 CountTextChars(GameTextReader* self);
void TruncateReaderText(GameTextReader* self, s32 count);
f32 SumTextWidth(GameTextReader* self);

#endif
