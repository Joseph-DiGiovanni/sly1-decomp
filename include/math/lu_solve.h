// SPDX-License-Identifier: CC0-1.0
// The functions of lu_solve.cpp.
#ifndef LU_SOLVE_H
#define LU_SOLVE_H

#include "common.h"

void FactorMatrixLU(s32 n, f32* matrix, f32* factor);
void SolveTransposedLU(s32 n, f32* factor, f32* rhs, f32* x);

#endif
