// SPDX-License-Identifier: CC0-1.0
// The C library's memory copy for ranges that may overlap.
#include "common.h"
#include "u128.h"
#include "unaligned_word.h"
#include "functions/memory_copy.h"
#include "functions/memory_move.h"

// Copies n bytes from src to dst, right even when the ranges overlap, and returns dst.
//
// Where dst lies inside the source range the copy goes back to front, in pieces that are each read whole
// before they are written: the bytes down to dst's last 16-byte boundary, then blocks of 32 bytes as
// quadwords when src is aligned there too, or of 16 as doublewords read from any address when it is not,
// then the first 15 bytes at most. Any other copy is safe front to back, and is left to CopyBytes unless
// it is the usual one, both ends 16-byte aligned and a multiple of 16 bytes.
void* MoveMemory(void* dst, const void* src, u32 n)
{
    u8* d = (u8*)dst;
    const u8* s = (const u8*)src;
    u32 blocks;

    if ((uptr)d - (uptr)s < n) {
        goto backward;   // dst is in the source range, or at its start
    }
    if (((uptr)d | (uptr)s | n) & 15) {
        return CopyBytes(dst, src, n);
    }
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
    return dst;

backward:
    d += n;
    s += n;
    if (n < 16) {
        goto first_bytes;
    }
    if (((uptr)d | (uptr)s) & 15) {
        goto unaligned;
    }
aligned:
    if (n & 16) {
        d -= 16;
        s -= 16;
        *(u128*)d = *(const u128*)s;
    }
    for (blocks = n >> 5; blocks != 0; blocks--) {
        u128 q0, q1;

        d -= 32;
        s -= 32;
        q0 = ((const u128*)s)[0];
        q1 = ((const u128*)s)[1];
        ((u128*)d)[0] = q0;
        ((u128*)d)[1] = q1;
    }
    if (n & 15) {
        goto first_bytes;
    }
    return dst;

unaligned:
    {
        u32 head = (uptr)d & 15;

        // Down to dst's last 16-byte boundary.
        if (head & 1) {
            *--d = *--s;
        }
        if (head & 2) {
            u8 b0, b1;

            d -= 2;
            s -= 2;
            b0 = s[0];
            b1 = s[1];
            d[0] = b0;
            d[1] = b1;
        }
        if (head & 4) {
            d -= 4;
            s -= 4;
            *(u32*)d = LOAD_WORD(s);
        }
        if (head & 8) {
            d -= 8;
            s -= 8;
            *(u64*)d = LOAD_DWORD(s);
        }
        n -= head;
    }
    if (((uptr)s & 15) == 0) {
        goto aligned;
    }
    // src is not aligned where dst is.
    for (blocks = n >> 4; blocks != 0; blocks--) {
        u64 w0, w1;

        d -= 16;
        s -= 16;
        w0 = LOAD_DWORD(s);
        w1 = LOAD_DWORD(s + 8);
        ((u64*)d)[0] = w0;
        ((u64*)d)[1] = w1;
    }

first_bytes:
    // The first 15 bytes at most, or all of a shorter copy.
    if (n & 8) {
        d -= 8;
        s -= 8;
        STORE_DWORD(d, LOAD_DWORD(s));
    }
    if (n & 4) {
        d -= 4;
        s -= 4;
        STORE_WORD(d, LOAD_WORD(s));
    }
    if (n & 2) {
        u8 b0, b1;

        d -= 2;
        s -= 2;
        b0 = s[0];
        b1 = s[1];
        d[0] = b0;
        d[1] = b1;
    }
    if (n & 1) {
        d[-1] = s[-1];
    }
    return dst;
}
