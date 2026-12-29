// SPDX-License-Identifier: CC0-1.0
// What an oscillator needs of a strip's packets.
#ifndef MODEL_BUILD_H
#define MODEL_BUILD_H

#include "common.h"
#include "objects/placed_object.h"
#include "render/packet_writer.h"
#include "animation/oscillator.h"

// What the rows of an oscillator frame are multiplied by for a vertex, its weight in them already: the cosine and sine
// of each of two waves' phases, or a wobble's offset from the pivot.
struct VertexTerms {
    f32 f[4];
};

// An oscillated part's pointers into a strip's packets (ModelStrip::oscillation), moved with the packets. For each
// oscillator frame: the DMA references the oscillator points at its frames (AttachPartToOscillator), which
// displace the positions and the texture coordinates, and the terms of each vertex they are multiplied by.
struct StripOscillation {
    Vec4* positions;        // the strip's vertex positions
    DmaRefAddress* positionFrameTags[OSCILLATOR_FRAME_CAPACITY];
    DmaRefAddress* texCoordFrameTags[OSCILLATOR_FRAME_CAPACITY];
    VertexTerms* vertexTerms[OSCILLATOR_FRAME_CAPACITY]; // one a vertex (RefreshOscillatorVertexTerms)
};

#endif
