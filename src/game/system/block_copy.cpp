// SPDX-License-Identifier: CC0-1.0
// Copies blocks of memory, in the largest units their addresses and size allow.
#include "common.h"
#include "system/block_copy.h"
#include "u128.h"
#include "system/word_copy.h"

// Copies count quadwords, four at a time after the odd ones.
void CopyQuadwords(void* dst, const void* src, s32 count)
{
    u128* to = (u128*)dst;
    const u128* from = (const u128*)src;
    s32 leftover = count & 3;
    s32 blockTotal = count - leftover;
    s32 done;
    for (done = 0; done < leftover; done++) {
        *to++ = *from++;
    }
    for (done = 0; done < blockTotal; done += 4) {
        u128 q0 = from[0];
        u128 q1 = from[1];
        u128 q2 = from[2];
        u128 q3 = from[3];
        to[0] = q0;
        to[1] = q1;
        to[2] = q2;
        to[3] = q3;
        from += 4;
        to += 4;
    }
}

// Copies size bytes, in the largest units (quadwords, words or bytes) that both addresses and the size are multiples
// of. It copies from the first byte on, so where the blocks overlap dst must be the lower one.
void CopyMemory(void* dst, const void* src, u32 size)
{
    u32 alignment = (u32)dst | (u32)src | size;
    if (alignment & (sizeof(u32) - 1)) {
        u8* to = (u8*)dst;
        const u8* from = (const u8*)src;
        for (u32 i = 0; i < size; i++) {
            *to++ = *from++;
        }
    } else if (alignment & (sizeof(u128) - 1)) {
        CopyWords(dst, src, size / sizeof(u32));
    } else {
        CopyQuadwords(dst, src, size / sizeof(u128));
    }
}
