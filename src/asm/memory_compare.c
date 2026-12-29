// SPDX-License-Identifier: CC0-1.0
// The C library's memory comparison.
#include "common.h"
#include "u128.h"
#include "unaligned_word.h"
#include "functions/memory_compare.h"

// What C cannot do with 128-bit values.

// a ^ b.
static __inline__ u128 XorQuad(u128 a, u128 b)
{
    u128 r;
    __asm__("pxor %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

// The two doublewords of v or-ed together: zero only when v is.
static __inline__ u64 FoldQuad(u128 v)
{
    u64 r;
    __asm__("pcpyud %0, %1, %1\n\tor %0, %0, %1" : "=&r"(r) : "r"(v));
    return r;
}

// a | b.
static __inline__ u128 OrQuad(u128 a, u128 b)
{
    u128 r;
    __asm__("por %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

// x's byte minus y's where two unequal words first differ in memory, which is at the lowest byte. The
// place is found without a branch: when the low half of the differing bits is clear it is in the high
// half, and so on down to a byte.
static __inline__ s32 WordDifference(u32 x, u32 y)
{
    u32 differ = x ^ y;
    u32 shift = ((differ & 0xFFFF) == 0) << 4;

    shift += (((differ >> shift) & 0xFF) == 0) << 3;
    return (s32)((x >> shift) & 0xFF) - (s32)((y >> shift) & 0xFF);
}

// The same for two unequal doublewords.
static __inline__ s32 DwordDifference(u64 x, u64 y)
{
    u64 differ = x ^ y;
    u32 shift = ((u32)differ == 0) << 5;

    shift += ((((u32)(differ >> shift)) & 0xFFFF) == 0) << 4;
    shift += ((((u32)(differ >> shift)) & 0xFF) == 0) << 3;
    return (s32)((u32)(x >> shift) & 0xFF) - (s32)((u32)(y >> shift) & 0xFF);
}

// Compares n bytes at a and b as unsigned bytes. Returns a's byte minus b's (-255 to 255) at the
// first place where they differ, or 0 when all n are equal.
//
// Equal pieces of 16 bytes are skipped first: as quadwords, two at a time, when both addresses are
// 16-byte aligned, else as doublewords read from any address. What is left is compared as a doubleword,
// a word and single bytes. Only the n bytes are compared, and no load reaches past the aligned
// doublewords that hold them.
s32 CompareMemory(const void* a, const void* b, u32 n)
{
    const u8* p = (const u8*)a;
    const u8* q = (const u8*)b;
    u64 x, y;

    if (n >= 16) {
        if ((((uptr)p | (uptr)q) & 15) == 0) {
            u32 blocks;

            if (n & 16) {
                if (FoldQuad(XorQuad(*(const u128*)p, *(const u128*)q)) != 0) {
                    goto unequal_piece;
                }
                p += 16;
                q += 16;
            }
            for (blocks = n >> 5; blocks != 0; blocks--) {
                u128 differ0 = XorQuad(((const u128*)p)[0], ((const u128*)q)[0]);
                u128 differ1 = XorQuad(((const u128*)p)[1], ((const u128*)q)[1]);

                if (FoldQuad(OrQuad(differ0, differ1)) != 0) {
                    if (FoldQuad(differ0) == 0) {
                        p += 16;
                        q += 16;
                    }
                    goto unequal_piece;
                }
                p += 32;
                q += 32;
            }
        } else {
            const u8* stop = p + (n - (n & 15));

            do {
                x = LOAD_DWORD(p);
                y = LOAD_DWORD(q);
                if (((x ^ y) | (LOAD_DWORD(p + 8) ^ LOAD_DWORD(q + 8))) != 0) {
                    goto unequal_piece;
                }
                p += 16;
                q += 16;
            } while (p != stop);
        }
        if ((n & 15) == 0) {
            return 0;
        }
    }
    if (n & 8) {
        x = LOAD_DWORD(p);
        y = LOAD_DWORD(q);
        if (x != y) {
            return DwordDifference(x, y);
        }
        p += 8;
        q += 8;
    }
    if (n & 4) {
        u32 v = LOAD_WORD(p);
        u32 w = LOAD_WORD(q);

        if (v != w) {
            return WordDifference(v, w);
        }
        p += 4;
        q += 4;
    }
    for (n &= 3; n != 0; n--) {
        if (*p != *q) {
            return *p - *q;
        }
        p++;
        q++;
    }
    return 0;

unequal_piece:
    // Somewhere in the 16 bytes at p and q.
    x = LOAD_DWORD(p);
    y = LOAD_DWORD(q);
    if (x == y) {
        x = LOAD_DWORD(p + 8);
        y = LOAD_DWORD(q + 8);
    }
    return DwordDifference(x, y);
}
