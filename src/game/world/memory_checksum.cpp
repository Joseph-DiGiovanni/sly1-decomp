// SPDX-License-Identifier: CC0-1.0
// The background check of the game's code against changes: a CRC that a few words are added to each frame.
#include "common.h"
#include "system/crc32.h"
#include "world/global_tables.h"
#include "world/memory_checksum.h"
#include "world/world_update.h"
#include "link_symbols.h"

// The checksum in progress: the next word, the bytes left and the CRC so far.
static u32* g_memoryChecksumCursor;
static s32 g_memoryChecksumRemaining;
static u32 g_memoryChecksumValue;

// The checksum starts one word into the executable and takes this many words a frame.
#define MEMORY_CHECKSUM_START ((u32*)(CODE_START_ADDRESS + 4))
#define MEMORY_CHECKSUM_WORDS_PER_FRAME 32

// Checks a little more of the game's code against changes, once a frame. The executable carries the
// word that brings the CRC-32 of the whole range to 0, so a pass that ends with any other value
// marks the check failed; no further pass starts after that.
void StepMemoryChecksum(void)
{
    if (g_memoryChecksumFailed == 0 && g_memoryChecksumRemaining == 0) {
        g_memoryChecksumCursor = MEMORY_CHECKSUM_START;
        g_memoryChecksumRemaining = (s32)g_memoryChecksumLength;
        g_memoryChecksumValue = CRC32_INITIAL;
    }
    if (g_memoryChecksumRemaining == 0) {
        return;
    }
    u32* cursor = g_memoryChecksumCursor;
    s32 bytesLeft = g_memoryChecksumRemaining;
    u32 crc = g_memoryChecksumValue;
    // Fold this frame's words into the running CRC, low byte first.
    for (s32 i = 0; i < MEMORY_CHECKSUM_WORDS_PER_FRAME && bytesLeft > 0; i++) {
        u32 word = *cursor;
        bytesLeft -= sizeof(*cursor);
        cursor++;
        crc = Crc32AddByte(g_crc32Table, crc, (u8)word);
        crc = Crc32AddByte(g_crc32Table, crc, (u8)(word >> 8));
        crc = Crc32AddByte(g_crc32Table, crc, (u8)(word >> 16));
        crc = Crc32AddByte(g_crc32Table, crc, (u8)(word >> 24));
    }
    g_memoryChecksumCursor = cursor;
    g_memoryChecksumValue = crc;
    g_memoryChecksumRemaining = bytesLeft;
    if (bytesLeft == 0 && crc != 0) {
        g_memoryChecksumFailed = 1;
    }
}
