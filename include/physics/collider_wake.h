// SPDX-License-Identifier: CC0-1.0
// Waking a collider's tree after something it touched has changed.
#ifndef COLLIDER_WAKE_H
#define COLLIDER_WAKE_H

#include "common.h"
#include "physics/collider.h"
#include "objects/placed_object.h"

// Wakes a collider's whole tree from rest. A locked tree never moves, so it is left alone.
inline void WakeUnlockedTree(Collider* collider)
{
    if (!collider->treeLocked) {
        ResetRootRestFrames(collider);
    }
}

#endif
