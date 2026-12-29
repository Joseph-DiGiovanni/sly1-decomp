// SPDX-License-Identifier: CC0-1.0
// ConveyorBelt: a collider that carries what touches it. Its contact points move with
// the belt's surface (ResolveConveyorBeltContact), and its texture scrolls along
// (ApplyConveyorBeltScroll).
#ifndef CONVEYOR_BELT_H
#define CONVEYOR_BELT_H

#include "physics/collider.h"

struct BodyContact;
struct BufferedStream;

struct ConveyorBelt : Collider {
    f32 speed;              // of the surface; 100 at set-up
    f32 scrollScaleU;       // the texture's scroll speed for a belt speed of 1, against the belt
    f32 scrollScaleV;
};

typedef char check_ConveyorBelt[sizeof(ConveyorBelt) == 0x560 ? 1 : -1];

void InitConveyorBelt(ConveyorBelt* self);
void LoadConveyorBelt(ConveyorBelt* self, BufferedStream* stream);
void StartConveyorBelt(ConveyorBelt* self);
void ResolveConveyorBeltContact(ConveyorBelt* self, BodyContact* contact, s32 end);
void SetConveyorBeltSpeed(ConveyorBelt* self, f32 speed);
void ApplyConveyorBeltScroll(ConveyorBelt* self);

#endif
