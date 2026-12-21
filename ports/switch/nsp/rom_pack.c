/**
 *    Name:        rom_pack.c
 *    Description: the makers' assets pack (outrunners.assets) out of the player's ROM set, as the computer's
 *                 first run makes it
 *    Version:     0.2.0
 *    Created:     30-10-2026
 *    Modified:    20-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The first run's step, the game's own: the assets out of the ROM set into the pack the devices' builds
 *    read (runtime/src/extract.c's game_assets_extract). In 1.x the first run wrote a folder, which this file
 *    loaded and wrote as the pack; 2.0.0's writes the pack itself, and this file still took it for a folder,
 *    so 2.0.0's makers made none.
 */
#include "rom_pack.h"

#include "game/extract.h"

const char *rom_pack_make(const char *rom, const char *pack)
{
	return game_assets_extract(rom, pack);
}
