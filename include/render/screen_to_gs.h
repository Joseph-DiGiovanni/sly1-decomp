// SPDX-License-Identifier: CC0-1.0
// The screen in the GS's coordinates. The game lays the screen out in units, 640 across and 492.8
// down in US (468.6 in PAL); the GS draws it into a field of half its lines, centered in the GS's
// coordinate space, in 12.4 fixed point. AddScreenVertex draws at a point of it.
#ifndef SCREEN_TO_GS_H
#define SCREEN_TO_GS_H

#include "common.h"
#include "render/gs_registers.h"
#include "render/gif_writer.h"

// The GS's field in pixels, the height of a line of the screen in layout units, and the field's lines in one unit. The
// screen has two lines for each of the field's.
#define GS_FIELD_WIDTH 640
#ifdef VERSION_EU
#define GS_FIELD_HEIGHT 256
#define SCREEN_LINE_HEIGHT 0.91525424f
#define GS_LINES_PER_UNIT 0.5462963f    // 1 / (2 * SCREEN_LINE_HEIGHT)
#else
#define GS_FIELD_HEIGHT 224
#define SCREEN_LINE_HEIGHT 1.1f
#define GS_LINES_PER_UNIT 0.45454547f   // 1 / (2 * SCREEN_LINE_HEIGHT)
#endif

// The screen in layout units.
#define SCREEN_WIDTH 640.0f
#define SCREEN_HEIGHT (2 * GS_FIELD_HEIGHT * SCREEN_LINE_HEIGHT)
#define SCREEN_CENTER_X (SCREEN_WIDTH / 2)
#define SCREEN_CENTER_Y (SCREEN_HEIGHT / 2)
#define SCREEN_LINES_PER_UNIT (1.0f / SCREEN_LINE_HEIGHT)

// From layout units to the -1..1 of the projection.
#define SCREEN_TO_PROJECTION_X (2.0f / SCREEN_WIDTH)
#define SCREEN_TO_PROJECTION_Y (2.0f / SCREEN_HEIGHT)

// The place on the screen, in layout units, of a projected point (-1 to 1, y up).
static inline f32 ProjectionToScreenX(f32 x) { return x * SCREEN_CENTER_X + SCREEN_CENTER_X; }
static inline f32 ProjectionToScreenY(f32 y) { return y * -SCREEN_CENTER_Y + SCREEN_CENTER_Y; }
// The projected point at a place on the screen.
static inline f32 ScreenToProjectionX(f32 x) { return x * SCREEN_TO_PROJECTION_X - 1.0f; }
static inline f32 ScreenToProjectionY(f32 y) { return 1.0f - y * SCREEN_TO_PROJECTION_Y; }

// The scissor rectangle of the whole screen.
#define GS_SCISSOR_FULL_SCREEN GS_SCISSOR(0, GS_FIELD_WIDTH - 1, 0, GS_FIELD_HEIGHT - 1)

// The depth drawn in front of everything (the screen's sprites and lines, the Binocucom's lens
// mask, the portrait windows).
#define GS_DEPTH_NEAREST 0x0FFFFFF0

// The field's top left corner in the GS's coordinate space, and the fixed-point units of a pixel.
#define GS_FIELD_LEFT (GS_DRAW_CENTER - GS_FIELD_WIDTH / 2)
#define GS_FIELD_TOP (GS_DRAW_CENTER - GS_FIELD_HEIGHT / 2)
#define GS_SUBPIXELS 16.0f

// A point of the screen in the GS's fixed-point coordinates.
struct ScreenToGs {
    static s32 X(f32 x)
    {
        return (s32)((x + GS_FIELD_LEFT) * GS_SUBPIXELS);
    }

    static s32 Y(f32 y)
    {
        return (s32)((y * GS_LINES_PER_UNIT + GS_FIELD_TOP) * GS_SUBPIXELS);
    }
};

// Adds a vertex at a point of the screen, in layout units, to the primitive being drawn. A larger depth is nearer
// (GS_DEPTH_NEAREST); 0 is the farthest.
static inline void AddScreenVertex(GifWriter* gs, f32 x, f32 y, u32 depth = 0)
{
    AddGifXyzfEntry(gs, ScreenToGs::X(x), ScreenToGs::Y(y), depth, 0);
}

// The same, but drawing nothing: a strip's first two, or a sprite's first.
static inline void AddScreenVertexNoDraw(GifWriter* gs, f32 x, f32 y, u32 depth = 0)
{
    AddGifXyzfNoDrawEntry(gs, ScreenToGs::X(x), ScreenToGs::Y(y), depth, 0);
}

#endif
