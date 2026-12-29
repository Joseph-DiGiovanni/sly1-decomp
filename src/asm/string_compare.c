// SPDX-License-Identifier: CC0-1.0
// The C library's string comparison.
#include "common.h"
#include "dword_bytes.h"
#include "functions/string_compare.h"

// Compares the strings a and b as unsigned bytes. Returns a's byte minus b's (-255 to 255) at the first
// place where they differ or where a ends, so 0 when they are equal.
//
// Two strings that lie the same way within a doubleword are compared byte by byte up to the first 8-byte
// boundary, then a doubleword at a time, or two when both are then 16-byte aligned, until two differ or
// a's holds its end. The aligned reads stay inside the doubleword, or the quadword, that holds the
// terminator. Other strings are compared byte by byte.
s32 CompareStrings(const char* a, const char* b)
{
    const u8* p = (const u8*)a;
    const u8* q = (const u8*)b;

    if ((((uptr)p ^ (uptr)q) & 7) == 0) {
        u64 ones = RepeatHalfword(0x0101);
        u64 x, y, mark;
        u32 shift;

        if ((uptr)p & 7) {
            goto align;
        }
    aligned:
        if (((uptr)p | ((uptr)p ^ (uptr)q)) & 8) {
            goto doublewords;
        }
        // Both are 16-byte aligned: the two doublewords of a quadword at a time.
        for (;;) {
            u64 x1, y1, mark1;

            x = ((const u64*)p)[0];
            y = ((const u64*)q)[0];
            x1 = ((const u64*)p)[1];
            y1 = ((const u64*)q)[1];
            mark = ZERO_BYTES(x, ones) | (x ^ y);
            mark1 = ZERO_BYTES(x1, ones) | (x1 ^ y1);
            if ((mark | mark1) != 0) {
                x = mark != 0 ? x : x1;
                y = mark != 0 ? y : y1;
                mark = mark != 0 ? mark : mark1;
                goto found;
            }
            p += 16;
            q += 16;
        }

    doublewords:
        for (;;) {
            x = *(const u64*)p;
            y = *(const u64*)q;
            mark = ZERO_BYTES(x, ones) | (x ^ y);
            if (mark != 0) {
                break;
            }
            p += 8;
            q += 8;
        }
    found:
        if (x == y) {
            return 0;   // the doublewords are equal and hold the terminator
        }
        // The lowest marked byte: when the low half of the mark is clear it is in the high half, and so on
        // down to a byte.
        shift = (mark << 32 == 0) << 5;
        shift += ((mark >> shift) << 48 == 0) << 4;
        shift += ((mark >> shift) << 56 == 0) << 3;
        return (s32)(((x >> shift) & 0xFF) - ((y >> shift) & 0xFF));

    align:
        // Bytes up to the first 8-byte boundary.
        do {
            if (*p == 0 || *p != *q) {
                return *p - *q;
            }
            p++;
            q++;
        } while ((uptr)p & 7);
        goto aligned;
    }
    while (*p != 0 && *p == *q) {
        p++;
        q++;
    }
    return *p - *q;
}
