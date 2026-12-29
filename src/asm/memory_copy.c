// SPDX-License-Identifier: CC0-1.0
// The C library's memory copy.
#include "common.h"
#include "u128.h"
#include "unaligned_word.h"
#include "functions/memory_copy.h"

// Copies n bytes from src to dst and returns dst. The result is that of a copy byte by byte from the
// first to the last, also when the ranges overlap.
//
// Where dst lies inside the source range, after its start, that copy reads back what it wrote, and the
// first bytes of the source repeat through dst; such a copy is made in steps no longer than the distance
// between the two. A copy onto itself goes the same way and changes nothing.
//
// Any other copy may go in larger pieces, each read before anything after it in dst is written: the bytes
// up to dst's first 16-byte boundary, then blocks of 32 bytes as quadwords when src is aligned there too,
// or of 16 as doublewords read from any address when it is not, then the last 15 bytes at most. The usual
// copy, both ends aligned and a multiple of 16 bytes, runs straight through; the code of the others comes
// after it.
void* CopyBytes(void* dst, const void* src, u32 n)
{
    u8* d = (u8*)dst;
    const u8* s = (const u8*)src;
    u32 blocks;

    if ((uptr)d - (uptr)s < n) {
        goto overlapping;   // dst is in the source range, or at its start
    }
    if (n < 16) {
        goto last_bytes;
    }
    if (((uptr)d | (uptr)s) & 15) {
        goto unaligned;
    }
aligned:
    if (n & 16) {
        *(u128*)d = *(const u128*)s;
        d += 16;
        s += 16;
    }
    for (blocks = n >> 5; blocks != 0; blocks--) {
        u128 q0 = ((const u128*)s)[0];
        u128 q1 = ((const u128*)s)[1];

        ((u128*)d)[0] = q0;
        ((u128*)d)[1] = q1;
        d += 32;
        s += 32;
    }
    if (n & 15) {
        goto last_bytes;
    }
    return dst;

unaligned:
    {
        u32 head = -(uptr)d & 15;

        // Up to dst's first 16-byte boundary.
        if (head & 1) {
            *d++ = *s++;
        }
        if (head & 2) {
            u8 b0 = s[0];
            u8 b1 = s[1];

            d[0] = b0;
            d[1] = b1;
            d += 2;
            s += 2;
        }
        if (head & 4) {
            *(u32*)d = LOAD_WORD(s);
            d += 4;
            s += 4;
        }
        if (head & 8) {
            *(u64*)d = LOAD_DWORD(s);
            d += 8;
            s += 8;
        }
        n -= head;
    }
    if (((uptr)s & 15) == 0) {
        goto aligned;
    }
    // src is not aligned where dst is.
    blocks = n >> 4;
    if (blocks != 0) {
        do {
            u64 w0 = LOAD_DWORD(s);
            u64 w1 = LOAD_DWORD(s + 8);

            ((u64*)d)[0] = w0;
            ((u64*)d)[1] = w1;
            d += 16;
            s += 16;
        } while (--blocks != 0);
    }
    n &= 15;

last_bytes:
    // The last 15 bytes at most, or all of a shorter copy.
    if (n & 8) {
        STORE_DWORD(d, LOAD_DWORD(s));
        d += 8;
        s += 8;
    }
    if (n & 4) {
        STORE_WORD(d, LOAD_WORD(s));
        d += 4;
        s += 4;
    }
    if (n & 2) {
        u8 b0 = s[0];
        u8 b1 = s[1];

        d[0] = b0;
        d[1] = b1;
        d += 2;
        s += 2;
    }
    if (n & 1) {
        *d = *s;
    }
    return dst;

overlapping:
    // Two aligned addresses are at least 16 bytes apart, or the same: quadwords and a doubleword can go
    // first, each written before the next is read.
    if ((((uptr)d | (uptr)s) & 15) == 0) {
        for (; n >= 16; n -= 16) {
            *(u128*)d = *(const u128*)s;
            d += 16;
            s += 16;
        }
        if (n >= 8) {
            *(u64*)d = *(const u64*)s;
            d += 8;
            s += 8;
            n -= 8;
        }
    }
    for (; n != 0; n--) {
        *d++ = *s++;
    }
    return dst;
}
