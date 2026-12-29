// SPDX-License-Identifier: CC0-1.0
// The functions of sort.cpp.
#ifndef SORT_H
#define SORT_H

#include "common.h"
#include "system/sort_compare_fn.h"

void SortElements(void* base, u32 n, u32 size, ElementCompareFn compare);

#endif
