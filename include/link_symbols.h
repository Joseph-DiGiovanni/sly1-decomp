// SPDX-License-Identifier: CC0-1.0
// The symbols the linker defines: its lists of the global constructors and destructors, and those of its
// script (link/sly1.ld), none of which is an object: a length or a size is the symbol's address.
#ifndef LINK_SYMBOLS_H
#define LINK_SYMBOLS_H

#include "common.h"

// Each list is a count, that many functions and a null.
extern "C" void* __CTOR_LIST__[];
extern "C" void* __DTOR_LIST__[];

extern u8 g_codeChecksumLength[];       // the code a CodeChecksum object covers (InitCodeChecksum)
extern u8 g_codeChecksumSize[];         // the code VerifyCodeChecksum covers
extern u8 g_memoryChecksumLength[];     // the code the background checksum covers (StepMemoryChecksum)
extern u8 g_movieChecksumLength[];      // the code the movie player's checksum covers (InitMoviePlayback)
extern u8 g_globalPointer[];
extern u8 g_heapBase[];                 // where the memory above the program starts
extern u8 g_heapBaseRoundUp[];          // the same plus 15, to be rounded down to a quadword

#endif
