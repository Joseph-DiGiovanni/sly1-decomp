// SPDX-License-Identifier: CC0-1.0
// The functions of unwind.c.
#ifndef UNWIND_H
#define UNWIND_H

#include "common.h"

struct CommonInfo;
struct FrameArray;
struct FrameDesc;
struct FrameSort;
struct FrameTable;
struct UnwindState;
struct UnwindWork;

#ifdef __cplusplus
extern "C" {
#endif
u8* ReadUnsignedLeb128(u8* input, u32* output);
u8* ReadSignedLeb128(u8* input, s32* output);
void MergeFrameLists(struct FrameArray* frames, struct FrameArray* added);
struct FrameDesc** SortCollectedFrames(struct FrameSort* sort, s32 count);
s32 CountFrameDescriptions(struct FrameDesc* desc);
void CollectFrameDescriptions(struct FrameDesc* desc, struct FrameSort* sort, u32* codeStart, u32* codeEnd);
void SortFrameTable(struct FrameTable* table);
struct FrameDesc* FindFrameDescription(void* pc);
u8* ParseCommonFrameRecord(struct FrameDesc* desc, struct CommonInfo* info);
u8* RunUnwindInstruction(u8* insn, struct UnwindWork* work, struct CommonInfo* info, u32* pc);
void RegisterFrameInfo(void* lists, struct FrameTable* table) __asm__("__register_frame_info_table");
struct FrameTable* DeregisterFrameInfo(void* lists) __asm__("__deregister_frame_info");
struct UnwindState* FindFrameUnwindState(void* target, struct UnwindState* out);
void SplitOutOfOrderFrames(struct FrameArray* frames, struct FrameArray* outOfOrder);
#ifdef __cplusplus
}
#endif

#endif
