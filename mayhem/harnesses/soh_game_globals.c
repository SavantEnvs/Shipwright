// Game-state globals that soh/soh/resource/type/Skeleton.cpp (SkeletonPatcher) reads, defined here in
// the state the game is in when it boots and mounts mod archives, before any scene or save is loaded:
// no PlayState (gPlayState == NULL, which SkeletonPatcher checks) and a zeroed SaveContext.
// The real definitions live in the game objects (z_play.c, z_common_data.c, z_inventory.c), which
// pull in the whole decomp; the two tables below are copied verbatim from soh/src/code/z_inventory.c.
#include <stdint.h>
#include "z64.h"

PlayState* gPlayState;
SaveContext gSaveContext;
u16 gEquipMasks[] = { 0x000F, 0x00F0, 0x0F00, 0xF000 };
u8 gEquipShifts[] = { 0, 4, 8, 12 };
