// SPDX-License-Identifier: CC0-1.0
// Work on the eight bytes of a doubleword at once, for the C library's fill and string functions.
// C and C++.
#ifndef DWORD_BYTES_H
#define DWORD_BYTES_H

#include "common.h"

// The low halfword of value in each halfword of a doubleword. With it 0x01 in every byte takes two
// instructions, where the compiler builds the constant in six.
static __inline__ u64 RepeatHalfword(u32 value)
{
    u64 r;
    __asm__("pcpyh %0, %1" : "=r"(r) : "r"(value));
    return r;
}

// Nonzero when one of x's bytes is zero; the lowest byte it marks, by its top bit, is then the first
// zero one. ones holds 0x01 in every byte. Subtracting it sets the top bit of a byte below 0x80 only
// where the byte is zero or a zero byte below it borrows.
#define ZERO_BYTES(x, ones) (((x) - (ones)) & ~(x) & ((ones) << 7))

#endif
