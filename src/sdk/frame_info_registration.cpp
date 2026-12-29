// SPDX-License-Identifier: CC0-1.0
// Registers the program's frame tables with the C++ runtime, which unwinds exceptions with them. The two
// functions are the first global constructor to run and the last destructor.
#include "common.h"
#include "frame_table.h"
#include "functions/unwind.h"

// The frame tables of the program's objects.
extern u8 g_frameInfoList[];

static FrameTable g_programFrameTable;

void RegisterProgramFrameInfo(void)
{
    RegisterFrameInfo(g_frameInfoList, &g_programFrameTable);
}

void ReleaseProgramFrameInfo(void)
{
    DeregisterFrameInfo(g_frameInfoList);
}
