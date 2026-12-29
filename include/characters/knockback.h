// SPDX-License-Identifier: CC0-1.0
// How a hit throws what it strikes.
#ifndef KNOCKBACK_H
#define KNOCKBACK_H

#include "common.h"
#include "objects/class_id.h"
#include "math/heading_direction.h"
#include "math/math_constants.h"
#include "player/player.h"
#include "player/player_state.h"
#include "characters/character.h"
#include "math/math_helpers.h"
#include "objects/object_class.h"

// Throws an object with a velocity; if it is Sly, he is knocked back.
inline void KnockBackObject(PlacedObject* object, Vec4* velocity)
{
    object->descriptor()->setVelocity(object, velocity);
    if (IsObjectOfKind(object, CLASS_PLAYER)) {
        SetPlayerState((Player*)object, PLAYER_STATE_HURT, PLAYER_SUBSTATE_KNOCKED_BACK);
    }
}

// Throws Sly backward with a velocity: he is knocked back and turns to face the way he came from.
inline void ThrowPlayerBackward(Player* player, Vec4* velocity)
{
    player->descriptor()->setVelocity(player, velocity);
    player->heading = WrapAngle(ArctangentOfRatio(velocity->y, velocity->x) + PI);
    TurnCharacterTowardHeading(player);
    SetPlayerState(player, PLAYER_STATE_HURT, PLAYER_SUBSTATE_KNOCKED_BACK);
}

#endif
