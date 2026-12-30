// SPDX-License-Identifier: CC0-1.0
// The game's memory. The heap is all of main memory above the program and the main thread's stack,
// and has no free list, only cursors:
//  - permanent memory, at the bottom, is never given back;
//  - front memory grows up from there and holds a level's data and objects: all of it is freed at
//    once when the next world loads;
//  - back memory grows down from the top: scratch space a function takes after PushBackMemoryMark
//    and gives back with PopBackMemoryMark.
// Bug: nothing notices when the front and the back meet.
// Also the copy routines, and the allocation hooks the libraries call.
#include "common.h"
#include "system/disc_file_range.h"
#include "system/recursive_lock.h"
#include "system/heap.h"
#include "system/threads.h"
#include "sdk/memory_set.h"
#include "link_symbols.h"
#include "u128.h"
#include "system/word_copy.h"

#define HEAP_TOP 0x2000000          // the end of the EE's 32 MB
#define HEAP_ALIGNMENT 16           // every block starts and ends on a quadword
#define HEAP_BACK_MARK_COUNT 50

static u8* g_heapBottom;
static u8* g_permanentCursor;
static u8* g_frontResetMark;               // where the front starts over, just above the permanent memory
static u8* g_frontCursor;
static u8* g_backCursor;
static u8* g_heapTop;
static RecursiveLock g_heapLock;           // held while back memory is in use
static s32 g_backMarkIndex;                // the last mark pushed; -1 for none
static u8* g_backMarks[HEAP_BACK_MARK_COUNT];

u8* g_heapStart = NULL;
u8* g_heapEnd;

// Sets a disc file's range to that of no file: all zeros.
void ClearDiscFileRange(DiscFileRange* range)
{
    FillMemory(range, 0, sizeof(DiscFileRange));
}

// Sets up the heap, empty.
void InitHeap(void)
{
    g_heapStart = (u8*)((s32)g_heapBaseRoundUp & -HEAP_ALIGNMENT);
    g_heapEnd = (u8*)HEAP_TOP;
    g_heapBottom = g_permanentCursor = g_frontResetMark = g_frontCursor = g_heapStart;
    g_backCursor = g_heapTop = g_heapEnd;
    g_backMarkIndex = -1;
    InitRecursiveLock(&g_heapLock);
}

// Takes a block that is never freed, and starts the front memory over above it. Returns null for a size of 0.
void* ReservePermanentMemory(s32 size)
{
    if (size == 0) {
        return NULL;
    }
    void* block = g_permanentCursor;
    g_permanentCursor += ALIGN_UP(size, HEAP_ALIGNMENT);
    g_frontResetMark = g_frontCursor = g_permanentCursor;
    return block;
}

// Does nothing: the size of a block is never checked.
void CheckAllocationSize(s32 size)
{
}

// Takes a block of front memory. Returns null for a size of 0.
void* AllocateFrontMemory(s32 size)
{
    if (size == 0) {
        return NULL;
    }
    CheckAllocationSize(size);
    void* block = g_frontCursor;
    g_frontCursor += ALIGN_UP(size, HEAP_ALIGNMENT);
    return block;
}

// Frees all the front memory.
void ResetFrontMemory(void)
{
    g_frontCursor = g_frontResetMark;
}

// Copies size bytes into a new block of front memory. Returns null for a size of 0.
void* CopyToFrontMemory(s32 size, void* src)
{
    void* block = AllocateFrontMemory(size);
    if (block) {
        CopyMemory(block, src, size);
    }
    return block;
}

// Takes a block of front memory filled with zeros. Returns null for a size of 0.
void* AllocateZeroedFrontMemory(s32 size)
{
    void* block = AllocateFrontMemory(size);
    if (block) {
        FillMemory(block, 0, size);
    }
    return block;
}

// Begins a use of back memory, which PopBackMemoryMark ends; uses nest. Holds the heap lock between.
void PushBackMemoryMark(void)
{
    EnterRecursiveLock(&g_heapLock);
    g_backMarks[++g_backMarkIndex] = g_backCursor;
}

// Takes a block of back memory. Returns null for a size of 0.
void* AllocateBackMemory(s32 size)
{
    if (size == 0) {
        return NULL;
    }
    CheckAllocationSize(size);
    g_backCursor -= ALIGN_UP(size, HEAP_ALIGNMENT);
    return g_backCursor;
}

// Takes a block of back memory filled with zeros. Returns null for a size of 0.
void* AllocateZeroedBackMemory(s32 size)
{
    void* block = AllocateBackMemory(size);
    if (block) {
        FillMemory(block, 0, size);
    }
    return block;
}

// Frees the back memory taken since the matching PushBackMemoryMark.
void PopBackMemoryMark(void)
{
    g_backCursor = g_backMarks[g_backMarkIndex--];
    LeaveRecursiveLock(&g_heapLock);
}

// The C++ runtime's allocator, for its exceptions: it never has any memory, so a throw terminates.
extern "C" void* AllocateRuntimeMemory(u32 size)
{
    return NULL;
}

// The C library's allocator for its signal table: it never has any memory either.
extern "C" void* AllocateSignalTable(LibraryState* state, s32 size)
{
    return NULL;
}

// The C++ runtime's way to free memory; it was never given any.
extern "C" void FreeRuntimeMemory(void* block)
{
}

// Operator new: front memory, filled with zeros.
void* AllocateObjectMemory(u32 size)
{
    return AllocateZeroedFrontMemory(size);
}

// Operator delete. Does nothing: front memory is freed all at once.
void FreeObjectMemory(void* object)
{
}

// Copies count quadwords, four at a time after the odd ones.
void CopyQuadwords(void* dst, const void* src, s32 count)
{
    u128* to = (u128*)dst;
    const u128* from = (const u128*)src;
    s32 leftover = count & 3;
    s32 blockTotal = count - leftover;
    s32 done;
    for (done = 0; done < leftover; done++) {
        *to++ = *from++;
    }
    for (done = 0; done < blockTotal; done += 4) {
        u128 q0 = from[0];
        u128 q1 = from[1];
        u128 q2 = from[2];
        u128 q3 = from[3];
        to[0] = q0;
        to[1] = q1;
        to[2] = q2;
        to[3] = q3;
        from += 4;
        to += 4;
    }
}

// Copies size bytes, in the largest units (quadwords, words or bytes) that both addresses and the size are multiples
// of. It copies from the first byte on, so where the blocks overlap dst must be the lower one.
void CopyMemory(void* dst, const void* src, u32 size)
{
    u32 alignment = (u32)dst | (u32)src | size;
    if (alignment & (sizeof(u32) - 1)) {
        u8* to = (u8*)dst;
        const u8* from = (const u8*)src;
        for (u32 i = 0; i < size; i++) {
            *to++ = *from++;
        }
    } else if (alignment & (sizeof(u128) - 1)) {
        CopyWords(dst, src, size / sizeof(u32));
    } else {
        CopyQuadwords(dst, src, size / sizeof(u128));
    }
}
