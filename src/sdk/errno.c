/* SPDX-License-Identifier: CC0-1.0 */
/* The C library's error number. */
#include "common.h"
#include "sdk/library_state.h"
#include "sdk/errno.h"

/* Where the last error's number is (errno). */
s32* GetErrorNumberAddress(void)
{
    return &g_libraryState->error;
}
