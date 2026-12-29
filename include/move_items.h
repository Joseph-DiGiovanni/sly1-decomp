// SPDX-License-Identifier: CC0-1.0
// Moving items within an array.
#ifndef MOVE_ITEMS_H
#define MOVE_ITEMS_H

#include "common.h"
#include "functions/memory_move.h"

// Moves count items of an array to another place in it; the two places may overlap.
template <class T> static inline void MoveItems(T* dst, const T* src, s32 count)
{
    MoveMemory(dst, src, count * sizeof(T));
}

#endif
