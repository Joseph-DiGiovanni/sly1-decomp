// SPDX-License-Identifier: CC0-1.0
// The globals of global_tables.cpp.
#ifndef GLOBAL_TABLES_H
#define GLOBAL_TABLES_H

#include "common.h"
#include "objects/base_object.h"
#include "system/disc_file_key.h"
#include "system/disc_read_mode.h"
#include "world/level_bonus.h"
#include "world/level_definition.h"
#include "objects/placed_object.h"
#include "math/shapes.h"

struct ClassHead;
struct ScreenElement;

#ifdef VERSION_EU
#include "ui/pal_language.h"
#endif

extern const DiscFileKey g_soundBankKeys[];
extern const s32 g_soundEntryForcedLoops[];
extern const ClassHead* const g_classDescriptorTable[];
extern const u32 g_crc32Table[];
extern const DiscReadMode g_discReadMode;
extern const u32 g_discCheckSector;
extern const u32 g_discCheckExpectedCrc;
#ifdef VERSION_EU
extern const DiscFileKey g_frontEndLevelKey[PAL_LANGUAGE_COUNT];
extern const DiscFileKey g_hideoutLevelKey[PAL_LANGUAGE_COUNT];
#else
extern const DiscFileKey g_frontEndLevelKey;
extern const DiscFileKey g_hideoutLevelKey;
#endif
extern const LevelDefinition g_levelDefinitions[];
#ifdef VERSION_EU
extern const s32 g_carmelitaBarkKeys[];
#else
extern const DiscFileKey g_carmelitaBarkKeys[];
#endif
extern const char g_scrambledPassword[];
extern const Mat3 g_identityMatrix;
extern const PaddedMat4A g_identityMatrix4;
extern const DiscFileKey g_memoryCardIconKey;
extern const DiscFileKey g_logoMovieKey;
extern const DiscFileKey g_movieKeys[];
extern ScreenElement* const g_screenElements[];
extern const LevelBonus g_levelBonuses[];
extern const Vec4 g_unitXVector;
extern const Vec4 g_unitYVector;
extern const Vec4 g_unitZVector;
extern const Vec4 g_zeroVector;
extern const Vec4 g_unitScale;
extern const Vec4 g_colliderBoundsStartMin;
extern const Vec4 g_colliderBoundsStartMax;
extern const u32 g_codeChecksumWords[];
extern u8 g_reservedData[56];
extern ClassHead g_emptyClass;
extern void* g_patrolStopGroupMethods[6];

#endif
