// SPDX-License-Identifier: CC0-1.0
// The C++ runtime's operator new for arrays (new[]).
#include "common.h"
#include "new.h"
#include "system/heap.h"

// Allocates an array from the game's heap, which does not check for a lack of memory: this never throws.
void* AllocateArrayMemory(u32 size) throw(bad_alloc) __asm__("__builtin_vec_new");
void* AllocateArrayMemory(u32 size) throw(bad_alloc)
{
    return AllocateObjectMemory(size);
}
