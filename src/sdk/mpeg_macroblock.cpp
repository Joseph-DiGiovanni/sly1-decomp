// SPDX-License-Identifier: CC0-1.0
// The MPEG library's motion compensation: works out what a macroblock is predicted from, and puts the
// predictions and the residual together.
#include "common.h"
#include "ee_registers.h"
#include "mpeg_decoder.h"
#include "functions/mpeg_decoder.h"
#include "functions/mpeg_ipu_decode.h"
#include "functions/mpeg_macroblock.h"
#include "functions/mpeg_motion_compensation.h"

// The routines that predict a block, by whether the vector has a vertical (1) and a horizontal (2) half
// pixel and whether the block is averaged with the prediction before it (4).
MpegBlockFn g_lumaBlockFunctions[] = {
    FetchLumaBlock,
    FetchLumaBlockHalfVertical,
    FetchLumaBlockHalfHorizontal,
    FetchLumaBlockHalfBoth,
    BlendLumaBlock,
    BlendLumaBlockHalfVertical,
    BlendLumaBlockHalfHorizontal,
    BlendLumaBlockHalfBoth,
};
MpegBlockFn g_chromaBlockFunctions[] = {
    FetchChromaBlock,
    FetchChromaBlockHalfVertical,
    FetchChromaBlockHalfHorizontal,
    FetchChromaBlockHalfBoth,
    BlendChromaBlock,
    BlendChromaBlockHalfVertical,
    BlendChromaBlockHalfHorizontal,
    BlendChromaBlockHalfBoth,
};

// A prediction's room in the macroblock's work buffer: the reference macroblock and the one below it,
// then the same two of the next column.
#define PREDICTION_COLUMN_BYTES (2 * MPEG_MACROBLOCK_BYTES)
#define PREDICTION_WORK_BYTES (2 * PREDICTION_COLUMN_BYTES)
// Where a macroblock's chroma starts: in a picture, and in the scratchpad, whose samples have 16 bits.
#define MACROBLOCK_CHROMA_OFFSET 0x100
#define SCRATCH_CHROMA_OFFSET 0x200

// Queues the current macroblock's predictions, starts fetching them into the scratchpad and works out
// where the macroblock goes in the picture. pending is 1 for a coded macroblock and more for a skipped
// one. Returns 0 on an invalid motion type.
s32 PrepareMacroblockPrediction(MpegDecoder* self, s32 index, s32 pending, s32 type, s32 motionType,
                                MpegMotionVector* vectors, s32* select, s32* dualPrime)
{
    s32 intra = type & MPEG_MB_INTRA;
    s32 row = index / self->mbWidth;
    s32 column = index % self->mbWidth;
    s32 pixelX = column * 16;
    s32 pixelY = row * 16;

    if (intra) {
        while ((EE_REGISTER(DMA_TO_SPR_CHCR) >> DMA_CHCR_STR_SHIFT) & 1) {
        }
        self->macroblock[self->currentMacroblock].predicted = 0;
    } else {
        if (motionType < MPEG_MOTION_FIELD || motionType > MPEG_MOTION_DUAL_PRIME) {
            ReportMpegErrorFormat(self, "Invalid modion type -- ignored(%d)", motionType);
            self->errored = 1;
            return 0;
        }
        QueueMacroblockPredictions(self, pixelX, pixelY, type, motionType, vectors, select, dualPrime);
        while ((EE_REGISTER(DMA_TO_SPR_CHCR) >> DMA_CHCR_STR_SHIFT) & 1) {
        }
        StartBlockChainToScratchpad(self);
        self->macroblock[self->currentMacroblock].predicted = 1;
    }
    if (pending == 1 && (type & MPEG_MB_PATTERN)) {
        self->macroblock[self->currentMacroblock].codedPattern = 1;
    } else {
        self->macroblock[self->currentMacroblock].codedPattern = 0;
    }
    self->macroblock[self->currentMacroblock].intra = intra;
    // A picture's macroblocks are stored column by column.
    if (self->pictureStructure == MPEG_STRUCTURE_FRAME) {
        MpegPicture* frame = self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_CURRENT];
        self->macroblock[self->currentMacroblock].destination =
            (u8*)(frame->address + (column * frame->mbHeight + row) * MPEG_MACROBLOCK_BYTES);
    } else {
        MpegPicture* field = self->pictureStructure == MPEG_STRUCTURE_BOTTOM_FIELD
                                 ? self->pictures[MPEG_SLOT_BOTTOM_FIELD + MPEG_SLOT_CURRENT]
                                 : self->pictures[MPEG_SLOT_TOP_FIELD + MPEG_SLOT_CURRENT];
        self->macroblock[self->currentMacroblock].destination =
            (u8*)(field->address + (column * field->mbHeight + row) * MPEG_MACROBLOCK_BYTES);
    }
    return 1;
}

// The top or bottom field of the newer reference.
static inline MpegPicture* NewerReferenceField(MpegDecoder* self, s32 bottomField)
{
    return bottomField ? self->pictures[MPEG_SLOT_BOTTOM_FIELD + MPEG_SLOT_NEWER_REFERENCE]
                       : self->pictures[MPEG_SLOT_TOP_FIELD + MPEG_SLOT_NEWER_REFERENCE];
}

// Queues a macroblock's predictions. vectors[0] and vectors[2] are its forward vectors, for the first
// and second field or half, vectors[1] and vectors[3] the backward ones; select tells in the same order
// which field each is predicted from.
void QueueMacroblockPredictions(MpegDecoder* self, s32 x, s32 y, s32 type, s32 motionType,
                                MpegMotionVector* vectors, s32* select, s32* dualPrime)
{
    s32 dual[4];
    MpegPicture* refs[2][2];  // [older or newer reference][top or bottom field]
    // The reference a field picture's prediction comes from. For a second field, the newer one holds the first
    // field of the same frame.
    s32 reference = MPEG_SLOT_NEWER_REFERENCE;  // not used: set again below
    s32 average = 0;
    s32 forward = type & MPEG_MB_FORWARD;

    self->macroblock[self->currentMacroblock].count = 0;
    // Forward. A P picture's macroblock without a forward vector is predicted from the same place in the
    // reference.
    if (forward || self->pictureType == MPEG_PICTURE_P) {
        if (self->pictureStructure == MPEG_STRUCTURE_FRAME) {
            s32 fieldRows = 1;  // a prediction of one field takes every other row
            // Field motion predicts each field from the reference field it selects; dual prime averages
            // each field's predictions from both reference fields.
            if (motionType == MPEG_MOTION_FRAME || !forward) {
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], 0, 0, 0, 16,
                                x, y, vectors[0].x, vectors[0].y, 0, 0);
            } else if (motionType == MPEG_MOTION_FIELD) {
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], select[0], 0,
                                0, 8, x, y, vectors[0].x, vectors[0].y >> 1, fieldRows, 0);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], select[2], 1,
                                0, 8, x, y, vectors[2].x, vectors[2].y >> 1, fieldRows, 0);
            } else if (motionType == MPEG_MOTION_DUAL_PRIME) {
                ComputeDualPrimeVectors(self, dual, dualPrime, vectors[0].x, vectors[0].y >> 1);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], 0, 0, 0, 8,
                                x, y, vectors[0].x, vectors[0].y >> 1, fieldRows, 0);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], 1, 0, 0, 8,
                                x, y, dual[0], dual[1], fieldRows, 1);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], 1, 1, 0, 8,
                                x, y, vectors[0].x, vectors[0].y >> 1, fieldRows, 0);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_OLDER_REFERENCE], 0, 1, 0, 8,
                                x, y, dual[2], dual[3], fieldRows, 1);
            } else {
                ReportMpegErrorFormat(self, "(a) invalid motion_type(%d)-0", motionType);
            }
        } else {
            // The second field of a P picture may be predicted from the first.
            s32 bottom = self->pictureStructure == MPEG_STRUCTURE_BOTTOM_FIELD;
            refs[MPEG_SLOT_OLDER_REFERENCE][0] = self->pictures[MPEG_SLOT_TOP_FIELD + MPEG_SLOT_OLDER_REFERENCE];
            refs[MPEG_SLOT_OLDER_REFERENCE][1] = self->pictures[MPEG_SLOT_BOTTOM_FIELD + MPEG_SLOT_OLDER_REFERENCE];
            refs[MPEG_SLOT_NEWER_REFERENCE][0] = self->pictures[MPEG_SLOT_TOP_FIELD + MPEG_SLOT_NEWER_REFERENCE];
            refs[MPEG_SLOT_NEWER_REFERENCE][1] = self->pictures[MPEG_SLOT_BOTTOM_FIELD + MPEG_SLOT_NEWER_REFERENCE];
            if (self->pictureType == MPEG_PICTURE_P && self->secondField != 0 && bottom != select[0]) {
                reference = MPEG_SLOT_NEWER_REFERENCE;
            } else {
                reference = MPEG_SLOT_OLDER_REFERENCE;
            }
            if (motionType == MPEG_MOTION_FIELD || !forward) {
                QueuePrediction(self, refs[reference][select[0]], 0, 0, 0, 16, x, y, vectors[0].x,
                                vectors[0].y, 0, 0);
            } else if (motionType == MPEG_MOTION_FRAME) {
                QueuePrediction(self, refs[reference][select[0]], 0, 0, 0, 8, x, y, vectors[0].x,
                                vectors[0].y, 0, 0);
                if (self->pictureType == MPEG_PICTURE_P && self->secondField != 0 && bottom != select[2]) {
                    reference = MPEG_SLOT_NEWER_REFERENCE;
                } else {
                    reference = MPEG_SLOT_OLDER_REFERENCE;
                }
                QueuePrediction(self, refs[reference][select[2]], 0, 0, 8, 8, x, y, vectors[2].x,
                                vectors[2].y, 0, 0);
            } else if (motionType == MPEG_MOTION_DUAL_PRIME) {
                if (self->secondField != 0) {
                    reference = MPEG_SLOT_NEWER_REFERENCE;
                } else {
                    reference = MPEG_SLOT_OLDER_REFERENCE;
                }
                ComputeDualPrimeVectors(self, dual, dualPrime, vectors[0].x, vectors[0].y);
                QueuePrediction(self, refs[MPEG_SLOT_OLDER_REFERENCE][bottom], 0, 0, 0, 16, x, y, vectors[0].x,
                                vectors[0].y, 0, 0);
                QueuePrediction(self, refs[reference][!bottom], 0, 0, 0, 16, x, y, dual[0], dual[1], 0, 1);
            } else {
                ReportMpegErrorFormat(self, "(b) invalid motion_type(%d)-1", motionType);
            }
        }
        average = 1;
    }

    // Backward, averaged with the forward one when there are both.
    if (type & MPEG_MB_BACKWARD) {
        if (self->pictureStructure == MPEG_STRUCTURE_FRAME) {
            s32 fieldRows = 1;  // a prediction of one field takes every other row
            if (motionType == MPEG_MOTION_FRAME) {
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_NEWER_REFERENCE], 0, 0, 0, 16,
                                x, y, vectors[1].x, vectors[1].y, 0, average);
            } else {
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_NEWER_REFERENCE], select[1], 0,
                                0, 8, x, y, vectors[1].x, vectors[1].y >> 1, fieldRows, average);
                QueuePrediction(self, self->pictures[MPEG_SLOT_FRAME + MPEG_SLOT_NEWER_REFERENCE], select[3], 1,
                                0, 8, x, y, vectors[3].x, vectors[3].y >> 1, fieldRows, average);
            }
        } else if (motionType == MPEG_MOTION_FIELD) {
            QueuePrediction(self, NewerReferenceField(self, select[1]), 0, 0, 0, 16, x, y,
                            vectors[1].x, vectors[1].y, 0, average);
        } else if (motionType == MPEG_MOTION_FRAME) {
            QueuePrediction(self, NewerReferenceField(self, select[1]), 0, 0, 0, 8, x, y,
                            vectors[1].x, vectors[1].y, 0, average);
            QueuePrediction(self, NewerReferenceField(self, select[3]), 0, 0, 8, 8, x, y,
                            vectors[3].x, vectors[3].y, 0, average);
        } else {
            ReportMpegErrorFormat(self, "(c) invalid motion_type(%d)-2", motionType);
        }
    }
}

// Queues one prediction of the current macroblock: height rows of the picture src, displaced by the
// vector (dx, dy) in half pixels, go to the rows of the macroblock from dstY on. With fieldRows the
// rows are every other one, of the fields srcField and dstField. The prediction is averaged with the
// one before it when average is set.
void QueuePrediction(MpegDecoder* self, MpegPicture* src, s32 srcField, s32 dstField, s32 dstY, s32 height,
                     s32 x, s32 y, s32 dx, s32 dy, s32 fieldRows, s32 average)
{
    u8* dst = self->scratchDestination;
    s32 sourceY, lumaSel, lumaBlock, chromaBlockColumn;
    s32 part = self->macroblock[self->currentMacroblock].count;
    MpegBlockPart* luma = &self->macroblock[self->currentMacroblock].lumaPart[part];
    MpegBlockPart* chroma = &self->macroblock[self->currentMacroblock].chromaPart[part];

    // The luma: the reference macroblock the source is in, and how many rows come from it before the
    // rest come from the one below. A luma row is 16 bytes in a picture and 32 in the scratchpad, whose
    // samples have 16 bits.
    s32 sourceX = (dx >> 1) + x;
    if (fieldRows) {
        sourceY = ((dy >> 1) << 1) + srcField + dstY + y;
    } else {
        sourceY = (dy >> 1) + srcField + dstY + y;
    }
    s32 blockColumn = sourceX >> 4;
    s32 blockRow = sourceY >> 4;
    lumaBlock = blockColumn * src->mbHeight + blockRow;
    s32 offsetY = sourceY - blockRow * 16;
    luma->offset = sourceX - blockColumn * 16;
    luma->dst = dst + (dstField + dstY) * 32;
    s32 halfX = dx & 1;
    s32 halfY = dy & 1;
    if (halfY) {
        if (offsetY + (height << fieldRows) >= 16) {
            s32 firstRows = (16 >> fieldRows) - (offsetY >> fieldRows) - 1;
            luma->rows = firstRows;
            luma->rest = height - firstRows;
        } else {
            luma->rows = height;
            luma->rest = 0;
        }
    } else if (offsetY + (height << fieldRows) > 16) {
        s32 firstRows = (16 >> fieldRows) - (offsetY >> fieldRows);
        luma->rows = firstRows;
        luma->rest = height - firstRows;
    } else {
        luma->rows = height;
        luma->rest = 0;
    }
    u8* work = self->macroblock[self->currentMacroblock].work + part * PREDICTION_WORK_BYTES;
    luma->src0 = work + offsetY * 16;
    luma->src1 = work + PREDICTION_COLUMN_BYTES + offsetY * 16;
    luma->stride = 16 << fieldRows;
    lumaSel = (average << 2) | (halfX << 1) | halfY;

    // The chroma: the same at half the resolution.
    s32 chromaDx = dx / 2;
    s32 chromaDy = dy / 2;
    s32 chromaHeight = height >> 1;
    s32 chromaDstY = dstY >> 1;
    sourceX = (chromaDx >> 1) + (x >> 1);
    if (fieldRows) {
        sourceY = ((chromaDy >> 1) << 1) + srcField + chromaDstY + (y >> 1);
    } else {
        sourceY = (chromaDy >> 1) + srcField + chromaDstY + (y >> 1);
    }
    s32 chromaBlockRow = sourceY >> 3;
    offsetY = sourceY - chromaBlockRow * 8;
    halfX = chromaDx & 1;
    chromaBlockColumn = sourceX >> 3;
    halfY = chromaDy & 1;
    chroma->offset = sourceX - chromaBlockColumn * 8;
    chroma->dst = dst + SCRATCH_CHROMA_OFFSET + (dstField + chromaDstY) * 16;
    if (halfY) {
        if (offsetY + (chromaHeight << fieldRows) >= 8) {
            s32 firstRows = (8 >> fieldRows) - (offsetY >> fieldRows) - 1;
            chroma->rows = firstRows;
            chroma->rest = chromaHeight - firstRows;
        } else {
            chroma->rows = chromaHeight;
            chroma->rest = 0;
        }
    } else if (offsetY + (chromaHeight << fieldRows) > 8) {
        s32 firstRows = (8 >> fieldRows) - (offsetY >> fieldRows);
        chroma->rows = firstRows;
        chroma->rest = chromaHeight - firstRows;
    } else {
        chroma->rows = chromaHeight;
        chroma->rest = 0;
    }
    u8* chromaWork =
        work + ((chromaBlockColumn - blockColumn) * 2 + (chromaBlockRow - blockRow)) * MPEG_MACROBLOCK_BYTES;
    chroma->src0 = chromaWork + MACROBLOCK_CHROMA_OFFSET + offsetY * 8;
    chroma->src1 = chromaWork + PREDICTION_COLUMN_BYTES + MACROBLOCK_CHROMA_OFFSET + offsetY * 8;
    chroma->stride = 8 << fieldRows;
    self->macroblock[self->currentMacroblock].luma[part] = g_lumaBlockFunctions[lumaSel];
    s32 chromaSel = (average << 2) | (halfX << 1) | halfY;
    self->macroblock[self->currentMacroblock].src0[part] = (u8*)(src->address + lumaBlock * MPEG_MACROBLOCK_BYTES);
    self->macroblock[self->currentMacroblock].src1[part] =
        (u8*)(src->address + (lumaBlock + src->mbHeight) * MPEG_MACROBLOCK_BYTES);
    self->macroblock[self->currentMacroblock].chroma[part] = g_chromaBlockFunctions[chromaSel];
    self->macroblock[self->currentMacroblock].count++;
}

// Predicts one of the two macroblocks, adds its residual and writes it to its picture.
void FinishMacroblock(MpegDecoder* self, s32 index)
{
    if (self->macroblock[index].predicted != 0) {
        for (s32 i = 0; i < self->macroblock[index].count; i++) {
            self->macroblock[index].luma[i](&self->macroblock[index].lumaPart[i]);
            self->macroblock[index].chroma[i](&self->macroblock[index].chromaPart[i]);
        }
    }
    if (self->macroblock[index].intra != 0 && self->macroblock[index].skipped != 0) {
        ReportMpegError(self, "intra && skip MB");
    }
    if (self->macroblock[index].intra != 0) {
        ClampMacroblock(self->macroblock[index].destination, self->macroblock[index].output);
    } else if (self->macroblock[index].skipped != 0) {
        ClampMacroblock(self->macroblock[index].destination, self->scratchDestination);
    } else {
        AddAndClampMacroblock(self->macroblock[index].destination, self->scratchDestination,
                              self->macroblock[index].output);
    }
}
