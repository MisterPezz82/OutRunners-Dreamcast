/**
 *    Name:        extract.c
 *    Description: the game's first run: its assets out of the player's ROM set, as the pack the game loads
 *                 (game/extract.h)
 *    Version:     0.2.0
 *    Created:     29-10-2026
 *    Modified:    19-12-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The pack is the one the game makes of extract_assets.py's folder, byte for byte but its maker's version
 *    (assets_pack.c's format; ports/headless/assets_check.c compares the two), out of the ROM set and
 *    extract_layout.c's tables, which hold no byte of the ROM:
 *    - the programs' data: the pieces extract_layout.c lists (without the code, which the C replaces), each its
 *      ROM bytes with the values its links and extract_values put in place of the ROM's, its links (a record's,
 *      its pointer, read from the ROM) and where its values lie (its units, from extract_unit_runs); then the
 *      sound program's names;
 *    - the tiles: the tile chips' 32768, 16 rows of 16 pens each;
 *    - the sprites: the sprite chips' words in the stretches extract_layout.c lists (big endian in the chips:
 *      the first pen in the top bits);
 *    - the samples: pcm_samples.txt's, a WAV's values for each name (the chips' signed bytes), where each group
 *      has them, and the MultiPCM's 512 headers by their fields, each sound with the place it starts at.
 *    It is written beside its place and moved there once whole: a pack cut short is never left.
 */
#include "game/extract.h"

#include "game/data.h"

#include "assets_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#define LINK_RECORD     1u          /* assets.c's link_what: a record's link, its value the ROM's pointer */
#define UNIT(width, place) ((uint8_t)((width) << 4 | (place)))    /* assets.c's: a byte's value's width, its place */
#define TILE_COUNT      0x8000u
#define TILE_BYTES      128u        /* 16 rows of 8 bytes, two pens a byte */
#define SOUNDS          0x200u
#define PCM_HEADER      12u
#define BOTH_SAMPLES    0x100000u   /* the MultiPCM's samples of both screens' sounds, whatever the sound set */
#define GROUP_SIZE      0x80000u    /* a group of samples (assets_media.c's) */
#define WAV_NAME        128u        /* the room for a WAV's name (assets_media.c's wav_sample) */
#define WORDS_AT_ONCE   0x4000u     /* sprite words a write */
#define PATH_SIZE       1200

static char problem[PATH_SIZE + 64];

/* ---- files ---- */

static void make_folder(const char *path)
{
#ifdef _WIN32
	_mkdir(path);
#else
	mkdir(path, 0755);
#endif
}

/* Every folder 'path' is in that is not there made (what is there stays) */
static void make_folders_of(const char *path)
{
	char partial[PATH_SIZE];
	const size_t length = strlen(path);

	if (length >= sizeof(partial))
		return;
	for (size_t at = 1; at < length; at++)
		if (path[at] == '/' || path[at] == '\\')
		{
			memcpy(partial, path, at);
			partial[at] = 0;
			make_folder(partial);
		}
}

static uint32_t little32(const uint8_t *bytes)
{
	return bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

/* 'value' into 'out' as 'width' bytes, little endian */
static void put_value(uint8_t *out, uint32_t value, unsigned width)
{
	for (unsigned byte = 0; byte < width; byte++)
		out[byte] = (uint8_t)(value >> (8 * byte));
}

/* ---- the programs' data ---- */

/* A piece's units ('size' bytes into 'units') from its runs (extract_units): whether they fill it exactly */
static int make_units(const char *runs, uint8_t *units, uint32_t size)
{
	uint32_t at = 0;

	memset(units, 0, size);
	while (*runs)
	{
		char *end;
		const unsigned long width = strtoul(runs, &end, 10);
		unsigned long count = 1;

		if (end == runs || width < 1 || width > 8)
			return 0;
		if (*end == 'x')
		{
			const char *number = end + 1;

			count = strtoul(number, &end, 10);
			if (end == number || count == 0)
				return 0;
		}
		if (count > (size - at) / width)
			return 0;
		for (; count; count--, at += (uint32_t)width)
			for (unsigned long place = 0; width > 1 && place < width; place++)
				units[at + place] = UNIT(width, place);
		while (*end == ' ')
			end++;
		runs = end;
	}
	return at == size;
}

/* The pieces of a region ('region': 0 the program's, 1 the sound's) into the pack: each its address, size,
   bytes (the ROM's, the links' and extract_values' values in place of theirs) and links; '*link' and '*value'
   go on from the region's first in extract_links and extract_values to the next region's */
static int put_region(FILE *output, unsigned region, const uint8_t *bytes, uint32_t size, const extract_piece *pieces,
	size_t count, size_t *link, size_t *value, size_t *units_of)
{
	uint8_t *data = NULL, *units = NULL;
	size_t room = 0;
	int written = pack_put32(output, (uint32_t)count);

	for (size_t index = 0; index < count && written; index++)
	{
		const extract_piece *piece = &pieces[index];
		const size_t first = *link;

		if (piece->address >= size || piece->size > size - piece->address)
		{
			snprintf(problem, sizeof(problem), "the piece %s of the game's data is not in the ROM set", piece->name);
			written = 0;
			break;
		}
		if (piece->size > room)
		{
			uint8_t *grown = realloc(data, piece->size), *grown_units = grown ? realloc(units, piece->size) : NULL;

			if (grown)
				data = grown;
			if (grown_units)
				units = grown_units;
			if (!grown || !grown_units)
			{
				snprintf(problem, sizeof(problem), "no memory for the game's data");
				written = 0;
				break;
			}
			room = piece->size;
		}
		memcpy(data, bytes + piece->address, piece->size);
		for (; *link < extract_link_count && extract_links[*link].region == region && extract_links[*link].piece == index;
			(*link)++)
		{
			const extract_link *each = &extract_links[*link];

			if (each->width > 4u || (each->what == LINK_RECORD && each->width != 0u) || each->at >= piece->size
				|| piece->size - each->at < (each->what == LINK_RECORD ? 4u : each->width))
				break;
			put_value(data + each->at, each->value, each->width);
		}
		for (; *value < extract_value_count && extract_values[*value].region == region
			&& extract_values[*value].piece == index; (*value)++)
		{
			const extract_value *each = &extract_values[*value];

			if (each->width == 0u || each->width > 4u || each->at >= piece->size || piece->size - each->at < each->width)
				break;
			put_value(data + each->at, each->value, each->width);
		}
		if ((*link < extract_link_count && extract_links[*link].region == region && extract_links[*link].piece == index)
			|| (*value < extract_value_count && extract_values[*value].region == region
				&& extract_values[*value].piece == index))
		{
			snprintf(problem, sizeof(problem), "the piece %s of the game's data is not as this build knows it",
			         piece->name);
			written = 0;
			break;
		}
		written = pack_put32(output, piece->address) && pack_put32(output, piece->size)
			&& pack_put_bytes(output, data, piece->size) && pack_put32(output, (uint32_t)(*link - first));
		for (size_t each = first; each < *link && written; each++)
		{
			const extract_link *made = &extract_links[each];
			const uint32_t which = made->what == LINK_RECORD ? little32(bytes + piece->address + made->at) : made->value;

			written = pack_put32(output, made->at) && pack_put32(output, made->what) && pack_put32(output, made->of)
				&& pack_put32(output, which);
		}
		/* (where its values lie: 1 and its units, or 0 for a piece of bytes only) */
		if (written && *units_of < extract_unit_run_count && extract_unit_runs[*units_of].region == region
			&& extract_unit_runs[*units_of].piece == index)
		{
			if (!make_units(extract_unit_runs[(*units_of)++].runs, units, piece->size))
			{
				snprintf(problem, sizeof(problem), "the piece %s of the game's data is not as this build knows it",
				         piece->name);
				written = 0;
				break;
			}
			written = pack_put32(output, 1u) && pack_put_bytes(output, units, piece->size);
		}
		else
			written = written && pack_put32(output, 0u);
	}
	free(data);
	free(units);
	return written;
}

/* ---- the media ---- */

/* The tiles: all of them there, then each one's 256 pens, row by row; the chips hold a row in 8 bytes, two
   pens a byte with the high nibble first, the byte pairs of each half of a row swapped (runtime/src/video.c) */
static int put_tiles(FILE *output)
{
	static const uint8_t byte_of_pair[8] = { 0, 2, 1, 3, 4, 6, 5, 7 };
	uint8_t present[TILE_COUNT / 8];
	int written;

	memset(present, 0xFF, sizeof(present));
	written = pack_put_bytes(output, present, sizeof(present));
	for (uint32_t tile = 0; tile < TILE_COUNT && written; tile++)
	{
		const uint8_t *rows = &game_tiles[(size_t)tile * TILE_BYTES];
		uint8_t pens[256];

		for (unsigned y = 0; y < 16; y++)
			for (unsigned x = 0; x < 16; x++)
			{
				const uint8_t byte = rows[y * 8 + byte_of_pair[x / 2]];

				pens[y * 16 + x] = (uint8_t)(x & 1u ? byte & 0x0Fu : byte >> 4);
			}
		written = pack_put_bytes(output, pens, sizeof(pens));
	}
	return written;
}

/* The sprite blocks: each its first word, how many, and the words as the host holds them */
static int put_sprites(FILE *output)
{
	static uint32_t words[WORDS_AT_ONCE];    /* (not on the stack: 64 KB) */
	int written = pack_put32(output, (uint32_t)extract_sprite_block_count);

	for (size_t block = 0; block < extract_sprite_block_count && written; block++)
	{
		const extract_block *each = &extract_sprite_blocks[block];

		if (each->first > GAME_SPRITES_SIZE / 4u || each->count > GAME_SPRITES_SIZE / 4u - each->first)
		{
			snprintf(problem, sizeof(problem), "the sprites are not in the ROM set as this build knows them");
			return 0;
		}
		written = pack_put32(output, each->first) && pack_put32(output, each->count);
		for (uint32_t done = 0; done < each->count && written; )
		{
			const uint32_t now = each->count - done < WORDS_AT_ONCE ? each->count - done : WORDS_AT_ONCE;

			for (uint32_t word = 0; word < now; word++)
			{
				const uint8_t *chips = &game_sprites[((size_t)each->first + done + word) * 4u];
				uint8_t *out = (uint8_t *)&words[word];

				put_value(out, (uint32_t)chips[0] << 24 | (uint32_t)chips[1] << 16 | (uint32_t)chips[2] << 8 | chips[3], 4);
			}
			written = pack_put_bytes(output, words, (size_t)now * 4u);
			done += now;
		}
	}
	return written;
}

/* The samples: the WAVs (a name each, in the order pcm_samples.txt first has it, the values of its last
   place), where each group has them (by their offsets: a group's place), and the 512 sounds' fields */
static int put_samples(FILE *output)
{
	size_t *wav_of = calloc(extract_sample_count ? extract_sample_count : 1, sizeof(*wav_of));
	size_t wavs = 0;
	int written;

	if (!wav_of)
	{
		snprintf(problem, sizeof(problem), "no memory for the samples");
		return 0;
	}
	for (size_t sample = 0; sample < extract_sample_count; sample++)
	{
		const extract_sample *each = &extract_samples[sample];
		size_t earlier = 0;

		if (each->offset > GAME_PCM_SIZE || each->length > GAME_PCM_SIZE - each->offset || strlen(each->name) >= WAV_NAME)
		{
			snprintf(problem, sizeof(problem), "the sample %.128s is not in the ROM set as this build knows it", each->name);
			free(wav_of);
			return 0;
		}
		while (earlier < sample && strcmp(extract_samples[earlier].name, each->name) != 0)
			earlier++;
		wav_of[sample] = earlier < sample ? wav_of[earlier] : wavs++;
	}
	written = pack_put32(output, (uint32_t)wavs);
	for (size_t wav = 0, sample = 0; wav < wavs && written; wav++)
	{
		char name[WAV_NAME] = { 0 };
		size_t last;

		while (wav_of[sample] != wav)
			sample++;
		for (last = extract_sample_count - 1u; wav_of[last] != wav; last--)
			;
		strcpy(name, extract_samples[sample].name);
		written = pack_put_bytes(output, name, sizeof(name)) && pack_put32(output, extract_samples[last].length)
			&& pack_put_bytes(output, game_pcm + extract_samples[last].offset, extract_samples[last].length);
	}
	written = written && pack_put32(output, (uint32_t)extract_sample_count);
	for (size_t sample = 0; sample < extract_sample_count && written; sample++)
		written = pack_put32(output, extract_samples[sample].offset) && pack_put32(output, (uint32_t)wav_of[sample]);
	free(wav_of);
	/* (each sound as sounds.txt has it and assets_media.c's sound_line keeps it: a sound of both screens' plays
	   from its place among them, another from its place in whatever group its screen's set picks; the tremolo's
	   low 4 bits) */
	for (uint32_t number = 0; number < SOUNDS && written; number++)
	{
		const uint8_t *raw = &game_pcm[number * PCM_HEADER];
		const uint32_t address = ((uint32_t)raw[0] << 16 | (uint32_t)raw[1] << 8 | raw[2]) & 0x1FFFFFu;
		const int both = address < BOTH_SAMPLES;
		const uint8_t fields[9] = { (uint8_t)(raw[8] >> 4), (uint8_t)(raw[8] & 0x0Fu), (uint8_t)(raw[9] >> 4),
			(uint8_t)(raw[9] & 0x0Fu), (uint8_t)(raw[10] & 0x0Fu), (uint8_t)(raw[10] >> 4), raw[7], (uint8_t)(raw[11] & 0x0Fu),
			(uint8_t)both };

		written = pack_put32(output, 0x10000u - ((uint32_t)raw[5] << 8 | raw[6])) && pack_put32(output, (uint32_t)raw[3] << 8 | raw[4])
			&& pack_put32(output, both ? address : address % GROUP_SIZE) && pack_put_bytes(output, fields, sizeof(fields));
	}
	return written;
}

/* ---- the first run ---- */

static uint32_t fnv_add(uint32_t hash, const void *bytes, size_t size)
{
	const uint8_t *byte = bytes;

	for (size_t index = 0; index < size; index++)
		hash = (hash ^ byte[index]) * 16777619u;
	return hash;
}

static uint32_t fnv_number(uint32_t hash, uint32_t number)
{
	const uint8_t bytes[4] = { (uint8_t)number, (uint8_t)(number >> 8), (uint8_t)(number >> 16), (uint8_t)(number >> 24) };

	return fnv_add(hash, bytes, sizeof(bytes));
}

uint32_t game_assets_version(void)
{
	static const struct
	{
		const extract_piece *pieces;
		const size_t *count;
	} regions[] = { { extract_program_pieces, &extract_program_piece_count }, { extract_sound_pieces, &extract_sound_piece_count } };
	uint32_t hash = 2166136261u;

	for (size_t region = 0; region < sizeof(regions) / sizeof(regions[0]); region++)
		for (size_t index = 0; index < *regions[region].count; index++)
		{
			const extract_piece *piece = &regions[region].pieces[index];

			hash = fnv_number(fnv_number(hash, piece->address), piece->size);
			hash = fnv_add(hash, piece->name, strlen(piece->name) + 1);
		}
	for (size_t index = 0; index < extract_link_count; index++)
	{
		const extract_link *link = &extract_links[index];

		hash = fnv_number(fnv_number(hash, (uint32_t)link->region << 16 | (uint32_t)link->what << 8 | link->width), link->piece);
		hash = fnv_number(fnv_number(fnv_number(hash, link->at), link->of), link->value);
	}
	for (size_t index = 0; index < extract_value_count; index++)
	{
		const extract_value *value = &extract_values[index];

		hash = fnv_number(fnv_number(hash, (uint32_t)value->region << 8 | value->width), value->piece);
		hash = fnv_number(fnv_number(hash, value->at), value->value);
	}
	for (size_t index = 0; index < extract_unit_run_count; index++)
	{
		hash = fnv_number(hash, (uint32_t)extract_unit_runs[index].region << 24 | extract_unit_runs[index].piece);
		hash = fnv_add(hash, extract_unit_runs[index].runs, strlen(extract_unit_runs[index].runs) + 1);
	}
	for (size_t index = 0; index < extract_sound_name_count; index++)
	{
		hash = fnv_number(hash, extract_sound_names[index].address);
		hash = fnv_add(hash, extract_sound_names[index].name, strlen(extract_sound_names[index].name) + 1);
	}
	for (size_t index = 0; index < extract_sprite_block_count; index++)
		hash = fnv_number(fnv_number(hash, extract_sprite_blocks[index].first), extract_sprite_blocks[index].count);
	for (size_t index = 0; index < extract_sample_count; index++)
	{
		hash = fnv_number(fnv_number(hash, extract_samples[index].offset), extract_samples[index].length);
		hash = fnv_add(hash, extract_samples[index].name, strlen(extract_samples[index].name) + 1);
	}
	return hash ? hash : 1u;    /* (0 is a pack's from the assets' folder) */
}

const char *game_assets_extract(const char *source, const char *path)
{
	const char *wrong = game_rom_set_load(source);
	char partial[PATH_SIZE];
	FILE *output;
	size_t link = 0, value = 0, units = 0;
	int written;

	if (wrong)
		return wrong;
	problem[0] = 0;
	if (strlen(path) + 6 >= sizeof(partial))
	{
		snprintf(problem, sizeof(problem), "the assets pack's place is too long");
		return problem;
	}
	snprintf(partial, sizeof(partial), "%s.part", path);
	make_folders_of(path);
	if (!(output = fopen(partial, "wb")))
	{
		snprintf(problem, sizeof(problem), "%s cannot be written", partial);
		return problem;
	}
	written = assets_pack_put_head(output, game_assets_version())
		&& put_region(output, 0, game_program, GAME_PROGRAM_SIZE, extract_program_pieces, extract_program_piece_count, &link,
			&value, &units)
		&& put_region(output, 1, game_sound, GAME_SOUND_SIZE, extract_sound_pieces, extract_sound_piece_count, &link, &value,
			&units);
	if (written && (link != extract_link_count || value != extract_value_count || units != extract_unit_run_count))
	{
		snprintf(problem, sizeof(problem), "the game's data is not as this build knows it");
		written = 0;
	}
	written = written && pack_put32(output, (uint32_t)extract_sound_name_count);
	for (size_t name = 0; name < extract_sound_name_count && written; name++)
	{
		const size_t length = strlen(extract_sound_names[name].name) + 1u;

		written = pack_put32(output, extract_sound_names[name].address) && pack_put32(output, (uint32_t)length)
			&& pack_put_bytes(output, extract_sound_names[name].name, length);
	}
	written = written && put_tiles(output) && put_sprites(output) && put_samples(output);
	if (fclose(output) != 0 || !written)
	{
		remove(partial);
		if (!problem[0])
			snprintf(problem, sizeof(problem), "%s cannot be written", path);
		return problem;
	}
	remove(path);
	if (rename(partial, path) != 0)
	{
		remove(partial);
		snprintf(problem, sizeof(problem), "%s cannot be written", path);
		return problem;
	}
	return NULL;
}
