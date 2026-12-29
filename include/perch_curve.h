// SPDX-License-Identifier: CC0-1.0
// The functions of perch_curve.cpp.
#ifndef PERCH_CURVE_H
#define PERCH_CURVE_H

#include "common.h"

struct PerchCurve;

void RegisterPerchCurve(PerchCurve* self);
void UnregisterPerchCurve(PerchCurve* self);
void CopyPerchCurve(PerchCurve* self, PerchCurve* src);

#endif
