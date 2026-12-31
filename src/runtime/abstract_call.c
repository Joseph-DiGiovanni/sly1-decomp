/* SPDX-License-Identifier: CC0-1.0 */
/* What the C++ runtime puts in a vtable for a pure virtual method. */
#include "runtime/abstract_call.h"
#include "runtime/throw.h"

/* Ends the program: a pure virtual method was called. */
void HandleAbstractCall(void)
{
    RunTerminateHook();
}
