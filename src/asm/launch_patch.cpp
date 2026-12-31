// SPDX-License-Identifier: CC0-1.0
// What the build has in place of the kernel library's patch of the kernel's start of a program. The patch makes
// the kernel of the oldest consoles end the running program's threads before it starts
// another program. The game never starts another, and the kernel ends the threads itself when a program exits.
#include "sdk/launch_patch.h"

// Does nothing (InitKernelLibrary calls it).
void InstallLaunchPatch(void)
{
}
