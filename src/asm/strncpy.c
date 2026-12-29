// SPDX-License-Identifier: CC0-1.0
// The C library's bounded string copy.
#include "common.h"
#include "dword_bytes.h"
#include "unaligned_word.h"
#include "functions/memory_set.h"
#include "functions/strncpy.h"

// x's bytes before the first zero one, which zeros (ZERO_BYTES) marks; the others are cleared.
#define BEFORE_ZERO(x, zeros) ((x) & ((((zeros) & -(zeros)) >> 7) - 1))

// Copies the string src into dst, at most n bytes, and returns dst. When src ends sooner the rest of the
// n bytes are set to zero; when it does not, dst gets no terminator.
//
// The copy goes byte by byte up to src's first 8-byte boundary, then a doubleword at a time while 8 bytes
// are left, stored at any address of dst. The doubleword that holds the terminator is stored with the
// bytes after it cleared, and FillMemory sets the zeros that follow. src is read no further than that
// doubleword. A dst less than 8 bytes after src would overwrite what the next doubleword reads, so that
// copy goes byte by byte throughout.
char* CopyStringBounded(char* dst, const char* src, u32 n)
{
    u8* d = (u8*)dst;
    const u8* s = (const u8*)src;
    u64 ones, x, zeros;

    if ((uptr)d - (uptr)s - 1 < 7) {
        goto bytes;
    }
    for (; ((uptr)s & 7) != 0; n--) {
        if (n == 0) {
            return dst;
        }
        if ((*d++ = *s++) == 0) {
            n--;
            goto zeros;
        }
    }
    ones = RepeatHalfword(0x0101);
    if ((uptr)d & 7) {
        goto unaligned;
    }
    for (; n >= 8; n -= 8) {
        x = *(const u64*)s;
        zeros = ZERO_BYTES(x, ones);
        if (zeros != 0) {
            *(u64*)d = BEFORE_ZERO(x, zeros);
            d += 8;
            n -= 8;
            goto zeros;
        }
        *(u64*)d = x;
        d += 8;
        s += 8;
    }
    goto bytes;

unaligned:
    for (; n >= 8; n -= 8) {
        x = *(const u64*)s;
        zeros = ZERO_BYTES(x, ones);
        if (zeros != 0) {
            STORE_DWORD(d, BEFORE_ZERO(x, zeros));
            d += 8;
            n -= 8;
            goto zeros;
        }
        STORE_DWORD(d, x);
        d += 8;
        s += 8;
    }

bytes:
    while (n != 0) {
        n--;
        if ((*d++ = *s++) == 0) {
            break;
        }
    }
zeros:
    if (n != 0) {
        FillMemory(d, 0, n);
    }
    return dst;
}
