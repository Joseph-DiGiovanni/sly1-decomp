// SPDX-License-Identifier: CC0-1.0
// What a line of the opening credits is posted by (PostOpeningCreditsLine): its text or, in PAL, its text id.
#ifndef CREDITS_LINE_TEXT_H
#define CREDITS_LINE_TEXT_H

#include "common.h"

#ifdef VERSION_EU
typedef s32 CreditsLineText;
#else
typedef char* CreditsLineText;
#endif

#endif
