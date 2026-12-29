// SPDX-License-Identifier: CC0-1.0
// A loading bar (InitLoadProgress, UpdateLoadProgress, DrawLoadProgressBar): the loader reports how much
// is left, and the bar shows how much of the first count is done. The bar is never shown: every function
// that sets `active` clears it. The startup and the level loads still report to one.
#ifndef LOAD_PROGRESS_H
#define LOAD_PROGRESS_H

#include "math/shapes.h"

struct GsColor;

struct LoadProgress {
    s32 active;             // whether reports are taken and the bar drawn; always 0
    s32 scale;              // what the bar's full width stands for: twice the whole
    s32 total;              // the whole: the first count reported
    s32 remaining;          // the last count reported
    s32 stalls;             // how many updates in a row brought no change
    Rgba barColor;          // the part done
    Rgba restColor;         // the rest, by how long the count has stalled: not at all,
    Rgba stalledColor;      // one update,
    Rgba longStalledColor;  // or more
};

typedef char check_LoadProgress[sizeof(LoadProgress) == 0x24 ? 1 : -1];

LoadProgress* InitLoadProgress(LoadProgress* self, GsColor barColor, GsColor restColor, GsColor stalledColor,
                               GsColor longStalledColor);
void BeginLoadProgress(LoadProgress* self);
void UpdateLoadProgress(LoadProgress* self, s32 remaining);
void EndLoadProgress(LoadProgress* self);
void DrawLoadProgressBar(LoadProgress* self);

#endif
