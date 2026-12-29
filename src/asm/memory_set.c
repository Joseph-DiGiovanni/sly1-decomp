// SPDX-License-Identifier: CC0-1.0
// The C library's memory fill.
#include "common.h"
#include "dword_bytes.h"
#include "u128.h"
#include "unaligned_word.h"
#include "functions/memory_set.h"

// The doubleword in both halves of a quadword.
static __inline__ u128 RepeatDword(u64 value)
{
    u128 r;
    __asm__("pcpyld %0, %1, %1" : "=r"(r) : "r"(value));
    return r;
}

// Sets n bytes at dst to value's low byte and returns dst.
//
// From 16 bytes on it stores whole quadwords from the first 16-byte boundary, four at a time. The bytes
// before that boundary and after the last quadword are covered by 16 bytes stored at the start and at the
// end, which overlap the quadwords and store the same value again. Shorter fills are covered the same way
// by two doublewords or two words, or go byte by byte. Nothing outside the n bytes is written.
void* FillMemory(void* dst, s32 value, u32 n)
{
    u8* d = (u8*)dst;
    u8* end = d + n;
    u32 half = (u8)value;
    u64 dword;
    u128 pattern;

    half |= half << 8;
    dword = RepeatHalfword(half);
    pattern = RepeatDword(dword);
    if (n >= 16) {
        u8* stop;
        u32 rest;

        // The usual destination is 16-byte aligned, as the heap's blocks are. Any other is first filled
        // up to its next 16-byte boundary.
        if ((uptr)d & 15) {
            goto unaligned;
        }
    aligned:
        rest = end - d;
        stop = end - (rest & 63);
        while (d != stop) {
            ((u128*)d)[0] = pattern;
            ((u128*)d)[1] = pattern;
            ((u128*)d)[2] = pattern;
            ((u128*)d)[3] = pattern;
            d += 64;
        }
        if (rest & 32) {
            ((u128*)d)[0] = pattern;
            ((u128*)d)[1] = pattern;
            d += 32;
        }
        if (rest & 16) {
            *(u128*)d = pattern;
        }
        if (rest & 15) {
            STORE_DWORD(end - 16, dword);
            STORE_DWORD(end - 8, dword);
        }
        return dst;
    unaligned:
        STORE_DWORD(d, dword);
        STORE_DWORD(d + 8, dword);
        d += 16 - ((uptr)d & 15);
        goto aligned;
    } else if (n >= 8) {
        STORE_DWORD(d, dword);
        STORE_DWORD(end - 8, dword);
    } else if (n >= 4) {
        STORE_WORD(d, (u32)dword);
        STORE_WORD(end - 4, (u32)dword);
    } else {
        while (d != end) {
            *d++ = (u8)half;
        }
    }
    return dst;
}
