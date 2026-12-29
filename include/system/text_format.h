// SPDX-License-Identifier: CC0-1.0
// The functions and globals of text_format.cpp.
#ifndef TEXT_FORMAT_H
#define TEXT_FORMAT_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
s32 PrintFormatted(const char* fmt, ...);
#ifdef __cplusplus
}

#include "ui/glyph_char.h"

struct FormatSpec;
struct OutputBuffer;

s32 ParseSignedDecimal(GlyphChar* text, s32* out);
s32 ParseFormatSpec(GlyphChar* at, FormatSpec* spec, u8** va);
void FormatStringArg(FormatSpec* spec, OutputBuffer* sink, const char* str);
s32 ExtractIntegerSign(FormatSpec* spec, u64* value);
s32 GetConversionRadix(GlyphChar conversion);
s32 WriteIntegerDigits(u8* buf, s32 capacity, u64 value, u32 radix);
void FormatIntegerArg(FormatSpec* spec, OutputBuffer* sink, u64 value);
s32 GetDecimalExponent(double value);
GlyphChar GetDecimalDigit(double value, s32 valueExponent, s32 place);
s32 FormatFloatDigits(char* buf, s32 capacity, FormatSpec* spec, double value);
void FormatFloatArg(FormatSpec* spec, OutputBuffer* sink, double value);
void FormatConversionArg(FormatSpec* spec, OutputBuffer* sink, u8** va, const char* conversion, s32 conversionLength);
s32 FormatToOutputBuffer(OutputBuffer* sink, const char* fmt, void* args);
s32 PrintFormattedVa(const char* fmt, void* ap);
s32 FormatToStringVa(char* dst, const char* fmt, void* ap);
s32 FormatToString(char* dst, const char* fmt, ...);
s32 FormatToStringBoundedVa(char* dst, s32 cap, const char* fmt, void* ap);
s32 FormatToStringBounded(char* dst, s32 cap, const char* fmt, ...);
extern u8 g_hexDigits[];
#endif

#endif
