// SPDX-License-Identifier: CC0-1.0
// The functions of abort.c.
#ifndef ABORT_H
#define ABORT_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void AbortProgram(void) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif

#endif
