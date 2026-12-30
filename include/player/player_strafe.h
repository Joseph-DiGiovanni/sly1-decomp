// SPDX-License-Identifier: CC0-1.0
// The functions and globals of player_strafe.cpp.
#ifndef PLAYER_STRAFE_H
#define PLAYER_STRAFE_H

#include "common.h"

struct BlendAnimation;
struct Character;
struct Player;
struct StrafeClip;

void CreateStrafeBlend(Character* self, StrafeClip* clips, BlendAnimation** out);
void UpdateStrafeBlendWeights(Player* self, StrafeClip* clips, BlendAnimation* blend);
void SetStrafeVelocityFromStick(Player* self, const StrafeClip* clips, BlendAnimation* blend, f32 stickHeading,
                                f32 stickLevel);

#endif
