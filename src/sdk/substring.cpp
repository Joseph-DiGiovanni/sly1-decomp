// SPDX-License-Identifier: CC0-1.0
// The C library's search for a string in another.
#include "common.h"

// The first place in a text where a pattern is, or NULL (strstr).
char* FindSubstring(char* text, char* pattern)
{
    if (*text == 0) {
        return *pattern ? NULL : text;
    }
    while (*text) {
        for (s32 i = 0;; i++) {
            if (pattern[i] == 0) {
                return text;
            }
            if (pattern[i] != text[i]) {
                break;
            }
        }
        text++;
    }
    return NULL;
}
