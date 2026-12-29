// SPDX-License-Identifier: CC0-1.0
// The command channel's write-back of the data cache; src/sdk/command_channel.cpp has the rest.
#include "common.h"
#include "system.h"
#include "functions/command_channel.h"

// A line of the EE's data cache, and the group of lines a long buffer goes by.
#define DATA_CACHE_LINE_SIZE 64
#define DATA_CACHE_GROUP_SIZE (8 * DATA_CACHE_LINE_SIZE)

// If the line at the address plus a constant offset is in the data cache, writes it back to memory when
// it was changed and drops it from the cache. The memory clobber keeps the stores to the buffer ahead of
// it, and the caller's Sync completes them.
static __inline__ void WriteBackInvalidateDataLine(u32 address, s32 offset)
{
    __asm__ volatile("cache 0x18, %1(%0)" : : "r"(address), "i"(offset) : "memory");
}

// Writes the data cache's lines that hold a byte of [data, data + size) back to memory and drops them
// from the cache, so that the IOP's DMA reads what the program wrote and the program later reads what is
// in memory. A size of 0 or less does nothing.
//
// Each cache operation has a sync right before it and one right after. Groups of eight lines go first,
// where one sync serves the two operations it lies between, and the other lines go one at a time. The
// usual buffer has one to three lines, so the groups' code is out of its way at the end.
extern "C" void WriteBackDataCacheRange(void* data, s32 size)
{
    if (size <= 0)
        return;
    u32 line = (u32)data & ~(DATA_CACHE_LINE_SIZE - 1);
    u32 stop = (((u32)data + size - 1) & ~(DATA_CACHE_LINE_SIZE - 1)) + DATA_CACHE_LINE_SIZE;
    u32 groupsSize = (stop - line) & ~(DATA_CACHE_GROUP_SIZE - 1);
    if (groupsSize != 0)
        goto groups;
lines:
    do {
        Sync();
        WriteBackInvalidateDataLine(line, 0);
        Sync();
        line += DATA_CACHE_LINE_SIZE;
    } while (line != stop);
    return;

groups:
    u32 groupsEnd = groupsSize + line;
    Sync();
    do {
        WriteBackInvalidateDataLine(line, 0);
        Sync();
        WriteBackInvalidateDataLine(line, DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 2 * DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 3 * DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 4 * DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 5 * DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 6 * DATA_CACHE_LINE_SIZE);
        Sync();
        WriteBackInvalidateDataLine(line, 7 * DATA_CACHE_LINE_SIZE);
        Sync();
        line += DATA_CACHE_GROUP_SIZE;
    } while (line != groupsEnd);
    if (line != stop)
        goto lines;
}
