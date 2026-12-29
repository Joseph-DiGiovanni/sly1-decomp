// SPDX-License-Identifier: CC0-1.0
// The functions of crossfade_animator.cpp.
#ifndef CROSSFADE_ANIMATOR_H
#define CROSSFADE_ANIMATOR_H

#include "common.h"

struct AnimatorParams;
struct CrossfadeAnimator;
struct Material;
struct MaterialCursor;

void LoadCrossfadeAnimator(CrossfadeAnimator* self, const AnimatorParams* src);
void BindCrossfadeAnimator(CrossfadeAnimator* self);
void SetCrossfadeMode(CrossfadeAnimator* self, s32 mode);
void StepCrossfadeAnimator(CrossfadeAnimator* self, f32 dt);
void SetCrossfadeRatio(CrossfadeAnimator* self, f32 ratio);
MaterialCursor* FindCrossfadeCursor(CrossfadeAnimator* self, const Material* material);

#endif
