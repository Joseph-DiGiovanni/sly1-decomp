// SPDX-License-Identifier: CC0-1.0
// The functions and globals of formatted_output.cpp.
#ifndef FORMATTED_OUTPUT_H
#define FORMATTED_OUTPUT_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void PrintBuffered(const char* format, ...);
#ifdef __cplusplus
}

s32 WriteSerialChar(s32 c);
void BufferOutputChar(s32 c);
void WriteConsoleChar(s32 c);
s32 RoundDoubleToInteger(u64 bits);
void FormatExponent(double value);
void FormatOutput(const char* format, char* args);
void PrintToOutputHook(const char* format, ...);
extern s32 g_outputLineLength;
#endif

#endif
