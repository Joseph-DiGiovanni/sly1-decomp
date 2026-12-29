// SPDX-License-Identifier: CC0-1.0
// The raccoon logo, Sly's calling card: a raccoon's head in triangles, which the wipe between levels
// closes into.
#ifndef RACCOON_LOGO_H
#define RACCOON_LOGO_H

#include "objects/base_object.h"
#include "render/gs_color.h"
#include "math/shapes.h"
#include "u128.h"

struct BufferedStream;

// A point of the logo, in its own units or on the screen, y down.
union LogoPoint {
    struct { f32 x; f32 y; f32 z; f32 w; };
    u128 v;
};

// A triangle, by its points' indexes.
struct LogoTriangle {
    s32 corners[3];
};

// A part of the logo in one color.
struct LogoTriangleList {
    GsColor color;
    s32 count;
    LogoTriangle* triangles;
};

enum LogoPart {
    LOGO_PART_SCREEN,       // what surrounds the head
    LOGO_PART_MASK,
    LOGO_PART_NOSE,
    LOGO_PART_EYES,
    LOGO_PART_MUZZLE,
    LOGO_PART_COUNT
};

struct RaccoonLogo : BaseObject {
    s32 pointCount;
    LogoPoint* points;
    LogoPoint boundsMin;
    LogoPoint boundsMax;
    f32 width;
    LogoTriangleList lists[LOGO_PART_COUNT]; // by LogoPart
};

typedef char check_RaccoonLogo[sizeof(RaccoonLogo) == 0xA0 ? 1 : -1];
typedef char check_LogoTriangleList[sizeof(LogoTriangleList) == 0x0C ? 1 : -1];

void InitRaccoonLogo(RaccoonLogo* self);
void LoadRaccoonLogo(RaccoonLogo* self, BufferedStream* reader);
void DrawRaccoonLogo(RaccoonLogo* self, f32 screenX, f32 screenY, f32 scale, f32 alpha);
void DrawRaccoonLogoWipe(RaccoonLogo* self, f32 progress);

extern GsColor g_logoGray;
extern GsColor g_logoBlue;
extern RaccoonLogo* g_raccoonLogo;

#endif
