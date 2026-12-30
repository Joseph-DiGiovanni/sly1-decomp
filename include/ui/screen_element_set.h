// SPDX-License-Identifier: CC0-1.0
// The functions of screen_element_set.cpp.
#ifndef SCREEN_ELEMENT_SET_H
#define SCREEN_ELEMENT_SET_H

#include "common.h"

void InstallScreenElements(void);
void SetUpScreenElements(void);
void UpdateScreenElements(void);
void HideScreenElements(void);
void ResetScreenElements(void);
void QueueEachScreenElementDraw(void);
void DrawScreenElements(void);

#endif
