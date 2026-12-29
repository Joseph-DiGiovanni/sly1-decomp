// SPDX-License-Identifier: CC0-1.0
// The functions and globals of shift_jis.cpp.
#ifndef SHIFT_JIS_H
#define SHIFT_JIS_H

#include "common.h"

u16 MapAsciiToShiftJis(u8 ch);
void ConvertStringToShiftJis(const char* src, u16* dst);
extern const char g_unusedKanjiTag[];

#endif
