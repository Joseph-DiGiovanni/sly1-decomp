// SPDX-License-Identifier: CC0-1.0
// The bit reader over a ring buffer that the MPEG demultiplexer reads its packs with
// (src/sdk/mpeg_bit_reader.cpp).
#ifndef MPEG_BIT_READER_H
#define MPEG_BIT_READER_H

#include "common.h"

struct BitReader {
    u64 window;             // the bits loaded and not yet consumed, from the top
    u8* origin;             // where the count of consumed bits starts
    u8* next;               // the next byte to load
    u32 loaded;             // how many bits of the window are loaded
    u64 consumed;           // how many bits have been consumed
    u8* bufStart;           // the ring buffer
    u8* bufEnd;
    u32 bufSize;
};

typedef char check_BitReader[sizeof(BitReader) == 0x30 ? 1 : -1];

void InitBitReader(BitReader* self, u8* data, u8* ringStart, u32 ringSize);
s32 PeekBits(BitReader* self, s32 bitCount);
u64 AdvanceBits(BitReader* self, s32 bitCount);
u32 ReadBits(BitReader* self, s32 bitCount);
s32 ReadBit(BitReader* self);
void SkipBytes(BitReader* self, s32 bytes);
u8* GetBitAddress(BitReader* self, s32 bitPosition);

#endif
