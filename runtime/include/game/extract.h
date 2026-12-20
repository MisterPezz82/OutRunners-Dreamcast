/**
 *    Name:        extract.h
 *    Description: the player's ROM set: for the tools that run the original code (the reference and the
 *                 translation scaffold, rom_set.c), and for the game's first run, which takes its assets out
 *                 of it (extract.c)
 *    Version:     0.4.0
 *    Created:     25-10-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The ROM set is MAME's 'orunners' (OutRunners, World), each of its 17 files known by its CRC32: in a
 *    .zip (stored or deflated) or a folder of its files (by MAME's names). The game itself never runs it: it
 *    loads its assets (game/assets.h), which extract_assets.py or the game's first run takes out of it once
 *    (the first run, as one pack: game/assets.h's assets_load_pack).
 */
#ifndef GAME_EXTRACT_H
#define GAME_EXTRACT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The ROM set at 'source' into game/data.h's regions, laid out as the board has them, the code too (for
   the reference and the scaffold, which run it): NULL, or what is wrong with it */
const char *game_rom_set_load(const char *source);

/* What the first run makes the assets pack with besides the ROM set (extract_layout.c, which
   tools/extract_layout.py writes from extract_assets.py's folder and its pack): positions, names and the
   decompilation's numbers, no byte of the ROM.
   A piece of the programs' data: where it starts in its region (the V70's program space, or the sound program's
   chip), how many bytes it holds, its name */
typedef struct
{
	uint32_t address;
	uint32_t size;
	const char *name;
} extract_piece;

extern const extract_piece extract_program_pieces[];
extern const size_t extract_program_piece_count;
extern const extract_piece extract_sound_pieces[];
extern const size_t extract_sound_piece_count;

/* A link of a piece's value (runtime/src/assets.c's piece_link): its region (0 the program's, 1 the sound
   program's), what it is (a function's number, a record or an array's index: assets.c's link_what), how many
   bytes of its value the piece holds in place of the ROM's (0, 2 or 4, little endian), the piece (by its
   index in its region's list), where in it, of what and which. A record's is the ROM's own pointer there, so
   its 'value' is 0 and the first run reads it */
typedef struct
{
	uint8_t region;
	uint8_t what;
	uint8_t width;
	uint32_t piece;
	uint32_t at;
	uint32_t of;
	uint32_t value;
} extract_link;

extern const extract_link extract_links[];
extern const size_t extract_link_count;

/* A value a piece holds in place of the ROM's that no link is (a device's place, say): its region, how many
   bytes (1 to 4, little endian), the piece, where in it, the value */
typedef struct
{
	uint8_t region;
	uint8_t width;
	uint32_t piece;
	uint32_t at;
	uint32_t value;
} extract_value;

extern const extract_value extract_values[];
extern const size_t extract_value_count;

/* Where a piece's values wider than a byte lie (assets.c's units, which the views and the tables of links count
   on): its region, the piece, and its values one after another as runs of values of one width ("4x30 2 1x3":
   30 of 4 bytes, one of 2, three bytes of their own), up to the piece's end. A piece of bytes only has none */
typedef struct
{
	uint8_t region;
	uint32_t piece;
	const char *runs;
} extract_units;

extern const extract_units extract_unit_runs[];
extern const size_t extract_unit_run_count;

/* A name of the sound program's data (sound/data/names.txt), by which the sound finds its tables: the name,
   its address. In the order of the names */
typedef struct
{
	const char *name;
	uint32_t address;
} extract_name;

extern const extract_name extract_sound_names[];
extern const size_t extract_sound_name_count;

/* A stretch of the sprite chips' words the pack keeps (none is all ones outside them): the first, how many */
typedef struct
{
	uint32_t first;
	uint32_t count;
} extract_block;

extern const extract_block extract_sprite_blocks[];
extern const size_t extract_sprite_block_count;

/* A sample of the MultiPCM's 4 MB (pcm_samples.txt), by its offset: where, how many bytes, its WAV's name
   (two at different offsets may share one) */
typedef struct
{
	uint32_t offset;
	uint32_t length;
	const char *name;
} extract_sample;

extern const extract_sample extract_samples[];
extern const size_t extract_sample_count;

/* The game's assets out of the ROM set at 'source' (a .zip or a folder, as game_rom_set_load reads it) into
   the assets pack 'path' (game/assets.h's, which assets_load_pack reads): the same pack the game makes of
   extract_assets.py's folder, byte for byte. NULL, or what failed, in words for the player */
const char *game_assets_extract(const char *source, const char *path);

/* The version of the assets this build of the game makes (a hash of extract_layout.c's tables) */
uint32_t game_assets_version(void);

#ifdef __cplusplus
}
#endif

#endif
