// SPDX-License-Identifier: CC0-1.0
// What the build links in place of src/sdk/launch_patch.cpp, whose patch it does without. The patch makes
// the kernel of the consoles that need it (IsLaunchPatchNeeded) end the running program's threads before it starts
// another program. The game never starts another, and the kernel ends the threads itself when a program exits.
#include "functions/launch_patch.h"

// Does nothing (InitKernelLibrary calls it).
void InstallLaunchPatch(void)
{
}
