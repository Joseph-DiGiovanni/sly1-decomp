// SPDX-License-Identifier: CC0-1.0
// The functions of heap_sort.cpp.
#ifndef HEAP_SORT_H
#define HEAP_SORT_H

#include "common.h"
#include "system/sort_compare_fn.h"

void SwapSortRecords(u8* base, s32 stride, s32 rowA, s32 rowB);
void HeapSortRecords(void* records, s32 n, s32 size, SortCompareFn compare);

#endif
