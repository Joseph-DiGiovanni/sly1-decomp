// SPDX-License-Identifier: CC0-1.0
// CodeChecksum (descriptor g_codeChecksumClass), an object that checks the game's own code
// with a CRC-32, a part of it each frame.
#ifndef CODE_CHECKSUM_H
#define CODE_CHECKSUM_H

#include "system/crc32.h"
#include "objects/placed_object.h"

struct CodeChecksum : PlacedObject {
    u32 crc;                // of the words so far
    u32* cursor;            // the next word to add
    s32 remaining;          // the bytes left
    u32 table[CRC32_TABLE_COUNT]; // of CRC32_POLYNOMIAL
    u8 reserved[4];
};

typedef char check_CodeChecksum[sizeof(CodeChecksum) == 0x6E0 ? 1 : -1];

void InitCodeChecksum(CodeChecksum* self);
void UpdateCodeChecksum(CodeChecksum* self, f32 dt);
extern s32 g_checksumMismatch[4];

#endif
