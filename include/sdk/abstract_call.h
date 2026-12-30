// SPDX-License-Identifier: CC0-1.0
// The functions of abstract_call.c.
#ifndef ABSTRACT_CALL_H
#define ABSTRACT_CALL_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void HandleAbstractCall(void) __asm__("__pure_virtual");
#ifdef __cplusplus
}
#endif

#endif
