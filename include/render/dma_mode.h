// SPDX-License-Identifier: CC0-1.0
// The modes the DMA library's reset and wait take (src/sdk/dma.c).
#ifndef DMA_MODE_H
#define DMA_MODE_H

// WaitDmaChannel's mode.
enum DmaWaitMode {
    DMA_WAIT_BLOCK = 0,     // wait until the transfer ends
    DMA_WAIT_POLL = 1,      // only answer whether the channel still transfers
};

// ResetDmaController's mode.
enum DmaResetMode {
    DMA_RESET_KEEP_ENABLE = 0,      // whether the controller is enabled (D_CTRL's DMAE) stays as it was
    DMA_RESET_ENABLE = 1,           // the controller is enabled after the reset
};

#endif
