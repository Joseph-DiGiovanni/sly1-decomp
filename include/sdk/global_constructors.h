// SPDX-License-Identifier: CC0-1.0
// The functions of global_constructors.cpp and global_constructors.cpp.
#ifndef GLOBAL_CONSTRUCTORS_H
#define GLOBAL_CONSTRUCTORS_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif
void RunConstructorList(void);
#ifdef __cplusplus
}

void RunConstructorsOnce(void);
#endif

#endif
